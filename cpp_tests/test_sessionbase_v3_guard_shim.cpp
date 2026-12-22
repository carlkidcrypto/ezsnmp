#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <future>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "sessionbase.h"

namespace {

enum class GetBehavior { Return, Throw, Block };

std::mutex g_state_mutex;
std::condition_variable g_state_changed;
GetBehavior g_get_behavior = GetBehavior::Return;
bool g_release_get = false;
int g_entered_gets = 0;
int g_active_gets = 0;
int g_max_active_gets = 0;
std::vector<std::pair<std::string, std::string>> g_cache_removals;

void reset_shim_state() {
   std::lock_guard<std::mutex> lock(g_state_mutex);
   g_get_behavior = GetBehavior::Return;
   g_release_get = false;
   g_entered_gets = 0;
   g_active_gets = 0;
   g_max_active_gets = 0;
   g_cache_removals.clear();
}

void release_blocked_gets() {
   {
      std::lock_guard<std::mutex> lock(g_state_mutex);
      g_release_get = true;
   }
   g_state_changed.notify_all();
}

bool wait_for_first_get_or_release() {
   bool entered;
   {
      std::unique_lock<std::mutex> lock(g_state_mutex);
      entered = g_state_changed.wait_for(lock, std::chrono::seconds(2),
                                         [] { return g_entered_gets == 1; });
      if (!entered) {
         g_release_get = true;
      }
   }
   if (!entered) {
      g_state_changed.notify_all();
   }
   return entered;
}

SessionBase make_v3_session(std::string const &username, std::string const &context_engine_id) {
   SessionOptions opts;
   opts.hostname = "localhost";
   opts.port_number = "161";
   opts.version = "3";
   opts.community = "";
   opts.context_engine_id = context_engine_id;
   opts.security_level = "noAuthNoPriv";
   opts.security_username = username;
   return SessionBase(opts);
}

SessionBase make_v2_session(bool print_oids_numerically) {
   SessionOptions opts;
   opts.hostname = "localhost";
   opts.port_number = "161";
   opts.version = "2c";
   opts.community = "public";
   opts.print_oids_numerically = print_oids_numerically;
   return SessionBase(opts);
}

std::vector<Result> empty_result(std::vector<std::string> const &, std::string const &) {
   return {};
}

} // namespace

void remove_v3_user_from_cache(std::string const &security_name,
                               std::string const &context_engine_id) {
   std::lock_guard<std::mutex> lock(g_state_mutex);
   g_cache_removals.emplace_back(security_name, context_engine_id);
}

std::vector<Result> snmpwalk(std::vector<std::string> const &args,
                             std::string const &init_app_name) {
   return empty_result(args, init_app_name);
}

std::vector<Result> snmpbulkwalk(std::vector<std::string> const &args,
                                 std::string const &init_app_name) {
   return empty_result(args, init_app_name);
}

std::vector<Result> snmpget(std::vector<std::string> const &, std::string const &) {
   std::unique_lock<std::mutex> lock(g_state_mutex);
   ++g_entered_gets;
   ++g_active_gets;
   g_max_active_gets = std::max(g_max_active_gets, g_active_gets);
   g_state_changed.notify_all();

   if (g_get_behavior == GetBehavior::Throw) {
      --g_active_gets;
      throw std::runtime_error("shim failure");
   }
   if (g_get_behavior == GetBehavior::Block) {
      g_state_changed.wait(lock, [] { return g_release_get; });
   }

   --g_active_gets;
   return {};
}

std::vector<Result> snmpgetnext(std::vector<std::string> const &args,
                                std::string const &init_app_name) {
   return empty_result(args, init_app_name);
}

std::vector<Result> snmpbulkget(std::vector<std::string> const &args,
                                std::string const &init_app_name) {
   return empty_result(args, init_app_name);
}

std::vector<Result> snmpset(std::vector<std::string> const &args,
                            std::string const &init_app_name) {
   return empty_result(args, init_app_name);
}

class SessionBaseV3GuardShimTest : public ::testing::Test {
  protected:
   void SetUp() override { reset_shim_state(); }
};

TEST_F(SessionBaseV3GuardShimTest, CleansCacheBeforeAndAfterException) {
   // Real SNMPv3 engine IDs are opaque binary data, so include NUL and non-ASCII bytes.
   std::string const binary_context_engine_id("\x80\x00\xff", 3);
   SessionBase session = make_v3_session("alice", binary_context_engine_id);
   g_get_behavior = GetBehavior::Throw;

   EXPECT_THROW((void)session.get(".1.3.6.1.2.1.1.1.0"), std::runtime_error);

   std::vector<std::pair<std::string, std::string>> const expected = {
       {"alice", binary_context_engine_id}, {"alice", binary_context_engine_id}};
   EXPECT_EQ(g_cache_removals, expected);
}

template <typename T>
struct ThreadedTask {
   std::future<T> future;
   std::thread worker;

   ~ThreadedTask() {
      if (worker.joinable()) {
         worker.join();
      }
   }

   ThreadedTask(ThreadedTask const &) = delete;
   ThreadedTask &operator=(ThreadedTask const &) = delete;
   ThreadedTask(ThreadedTask &&) noexcept = default;
   ThreadedTask &operator=(ThreadedTask &&) noexcept = default;

   T get() {
      T result = future.get();
      if (worker.joinable()) {
         worker.join();
      }
      return result;
   }

   template <typename Rep, typename Period>
   std::future_status wait_for(std::chrono::duration<Rep, Period> const &timeout) const {
      return future.wait_for(timeout);
   }
};

template <>
struct ThreadedTask<void> {
   std::future<void> future;
   std::thread worker;

   ~ThreadedTask() {
      if (worker.joinable()) {
         worker.join();
      }
   }

   ThreadedTask(ThreadedTask const &) = delete;
   ThreadedTask &operator=(ThreadedTask const &) = delete;
   ThreadedTask(ThreadedTask &&) noexcept = default;
   ThreadedTask &operator=(ThreadedTask &&) noexcept = default;

   void get() {
      future.get();
      if (worker.joinable()) {
         worker.join();
      }
   }

   template <typename Rep, typename Period>
   std::future_status wait_for(std::chrono::duration<Rep, Period> const &timeout) const {
      return future.wait_for(timeout);
   }
};

template <typename Fn>
auto spawn_task(Fn &&fn) {
   using R = std::invoke_result_t<Fn>;
   std::packaged_task<R()> task(std::forward<Fn>(fn));
   auto fut = task.get_future();
   return ThreadedTask<R>{std::move(fut), std::thread(std::move(task))};
}

TEST_F(SessionBaseV3GuardShimTest, SerializesConcurrentV3OperationsAndTheirCleanup) {
   SessionBase first = make_v3_session("alice", "engine-a");
   SessionBase second = make_v3_session("bob", "engine-b");
   g_get_behavior = GetBehavior::Block;

   auto first_get = spawn_task([&first] { return first.get(".1"); });
   ASSERT_TRUE(wait_for_first_get_or_release());

   auto second_get = spawn_task([&second] { return second.get(".1"); });
   {
      std::unique_lock<std::mutex> lock(g_state_mutex);
      EXPECT_FALSE(g_state_changed.wait_for(lock, std::chrono::milliseconds(100),
                                            [] { return g_entered_gets > 1; }));
      EXPECT_EQ(g_max_active_gets, 1);
   }
   release_blocked_gets();

   EXPECT_TRUE(first_get.get().empty());
   EXPECT_TRUE(second_get.get().empty());
   EXPECT_EQ(g_entered_gets, 2);
   EXPECT_EQ(g_max_active_gets, 1);

   std::vector<std::pair<std::string, std::string>> const expected = {
       {"alice", "engine-a"}, {"alice", "engine-a"}, {"bob", "engine-b"}, {"bob", "engine-b"}};
   EXPECT_EQ(g_cache_removals, expected);
}

TEST_F(SessionBaseV3GuardShimTest, AllowsConcurrentV2Operations) {
   SessionBase first = make_v2_session(false);
   SessionBase second = make_v2_session(true);
   g_get_behavior = GetBehavior::Block;

   auto first_get = spawn_task([&first] { return first.get(".1"); });
   ASSERT_TRUE(wait_for_first_get_or_release());

   auto second_get = spawn_task([&second] { return second.get(".1"); });
   {
      std::unique_lock<std::mutex> lock(g_state_mutex);
      EXPECT_TRUE(g_state_changed.wait_for(lock, std::chrono::seconds(2),
                                           [] { return g_entered_gets == 2; }));
      EXPECT_EQ(g_max_active_gets, 2);
      EXPECT_TRUE(g_cache_removals.empty());
   }
   release_blocked_gets();

   EXPECT_TRUE(first_get.get().empty());
   EXPECT_TRUE(second_get.get().empty());
   EXPECT_EQ(g_entered_gets, 2);
   EXPECT_EQ(g_max_active_gets, 2);
   EXPECT_TRUE(g_cache_removals.empty());
}

TEST_F(SessionBaseV3GuardShimTest, SerializesContextEngineIdSetterAndCleanup) {
   SessionBase session = make_v3_session("alice", "engine-old");
   g_get_behavior = GetBehavior::Block;

   auto get = spawn_task([&session] { return session.get(".1"); });
   ASSERT_TRUE(wait_for_first_get_or_release());

   std::promise<void> setter_started;
   auto setter_started_future = setter_started.get_future();
   auto setter = spawn_task([&session, &setter_started] {
      setter_started.set_value();
      session._set_context_engine_id("engine-new");
   });

   auto const started_status = setter_started_future.wait_for(std::chrono::seconds(2));
   bool const setter_started_in_time = started_status == std::future_status::ready;
   if (!setter_started_in_time) {
      // Release the get before a fatal assertion can destroy and join its blocked future.
      release_blocked_gets();
   }
   ASSERT_TRUE(setter_started_in_time);
   EXPECT_TRUE(setter.wait_for(std::chrono::milliseconds(100)) == std::future_status::timeout);
   {
      std::lock_guard<std::mutex> lock(g_state_mutex);
      std::vector<std::pair<std::string, std::string>> const expected = {{"alice", "engine-old"}};
      EXPECT_EQ(g_cache_removals, expected);
   }

   release_blocked_gets();
   EXPECT_TRUE(get.get().empty());
   setter.get();

   EXPECT_EQ(session._get_context_engine_id(), "engine-new");
   std::vector<std::pair<std::string, std::string>> const expected = {
       {"alice", "engine-old"}, {"alice", "engine-old"}, {"alice", "engine-new"}};
   EXPECT_EQ(g_cache_removals, expected);
}
