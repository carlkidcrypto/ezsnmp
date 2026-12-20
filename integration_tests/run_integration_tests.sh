#!/bin/bash

# --- Script Usage and Input Validation ---

show_help() {
	cat << EOF
Usage: $0 [OPTIONS]

Run integration tests for ezsnmp project.

Options:
  -h, --help            Show this help message and exit
  --preserve-logs       Preserve previous test logs in a timestamped folder
                        instead of deleting them

Examples:
  $0                    # Run all integration tests
  $0 --preserve-logs    # Run all tests and preserve old logs

Available Tests:
  - test_file_descriptors.py          File descriptor handling tests
  - test_concurrent_stderr_capture.py Multi-threaded failing-stderr capture tests
  - test_swig_perf.py                 SWIG/C++ hot-path performance benchmarks (#1578-#1582)
  - test_snmp_get.py             SNMP get operations (2,4,8,16,32 workers)
  - test_snmp_walk.py            SNMP walk operations (2,4,8,16,32 workers)
  - test_snmp_bulkwalk.py        SNMP bulkwalk operations (2,4,8,16,32 workers)

EOF
	exit 0
}

PRESERVE_LOGS=0

# Parse command line arguments
while [[ $# -gt 0 ]]; do
	case $1 in
		-h|--help)
			show_help
			;;
		--preserve-logs)
			PRESERVE_LOGS=1
			shift
			;;
		*)
			echo "ERROR: Unknown option: $1"
			echo ""
			echo "Run '$0 --help' for usage information."
			exit 1
			;;
	esac
done

# --- Handle Previous Logs ---
if [[ ${PRESERVE_LOGS} -eq 1 ]]; then
	# Check if there are any existing test_results directories to preserve
	HAS_LOGS=0
	if compgen -G "test_results_*/" > /dev/null; then
		HAS_LOGS=1
	fi
	
	if [[ ${HAS_LOGS} -eq 1 ]]; then
		echo "Preserving previous logs..."
		for dir in test_results_*; do
			if [[ -d "$dir" ]]; then
				# Extract timestamp from directory name
				OLD_TIMESTAMP=$(echo "$dir" | sed 's/test_results_//')
				# Create new directory name with previous_results prefix
				PREV_DIR="previous_results_${OLD_TIMESTAMP}"
				echo "  - Moving: $dir -> $PREV_DIR"
				mv "$dir" "$PREV_DIR"
			fi
		done
		echo "Previous logs preserved."
	else
		echo "No previous logs found to preserve."
	fi
else
	echo "Removing previous logs..."
	rm -rf test_results_*/
fi
echo "--------------------------------------------------"

# --- Create output directory with timestamp ---
TIMESTAMP=$(date +%m_%d_%y_%H_%M_%S_%3N)
OUTPUT_DIR="test_results_${TIMESTAMP}"
mkdir -p "$OUTPUT_DIR"

echo "=========================================="
echo "Starting Integration Tests"
echo "Output directory: $OUTPUT_DIR"
echo "Started at: $(date)"
echo "=========================================="

# --- Run file descriptor tests ---
OVERALL_EXIT_CODE=0
TEST_TIMEOUT_SECONDS="${EZSNMP_TEST_TIMEOUT_SECONDS:-180}"

run_with_timeout() {
	local timeout_secs="$1"
	shift
	if command -v timeout >/dev/null 2>&1; then
		timeout --kill-after=10 "${timeout_secs}" "$@"
	elif command -v gtimeout >/dev/null 2>&1; then
		gtimeout --kill-after=10 "${timeout_secs}" "$@"
	else
		python3 -c '
import subprocess, sys
timeout_s = float(sys.argv[1])
cmd = sys.argv[2:]
proc = subprocess.Popen(cmd)
try:
    sys.exit(proc.wait(timeout=timeout_s))
except subprocess.TimeoutExpired:
    print(f"ERROR: Command timed out after {timeout_s}s: {cmd}", file=sys.stderr, flush=True)
    proc.terminate()
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait()
    sys.exit(124)
' "${timeout_secs}" "$@"
	fi
}

echo ""
echo "[$(date +%H:%M:%S)] Running file descriptor tests..."
START_TIME=$(date +%s)
run_with_timeout "$TEST_TIMEOUT_SECONDS" python3 test_file_descriptors.py "$OUTPUT_DIR" 2>&1 | tee "$OUTPUT_DIR/test_file_descriptors.log"
TEST_EXIT_CODE=${PIPESTATUS[0]}
END_TIME=$(date +%s)
DURATION=$((END_TIME - START_TIME))

if [[ "$TEST_EXIT_CODE" -eq 0 ]]; then
	printf '[%s] PASS: File descriptor tests completed successfully (%ds)\n' "$(date +%H:%M:%S)" "$DURATION"
else
	printf '[%s] FAIL: File descriptor tests failed with exit code %d (%ds)\n' "$(date +%H:%M:%S)" "$TEST_EXIT_CODE" "$DURATION"
	OVERALL_EXIT_CODE=1
fi

# --- Run concurrent failing-stderr capture tests ---
echo ""
echo "[$(date +%H:%M:%S)] Running concurrent failing-stderr capture tests..."
START_TIME=$(date +%s)
run_with_timeout "$TEST_TIMEOUT_SECONDS" python3 test_concurrent_stderr_capture.py "$OUTPUT_DIR" 2>&1 | tee "$OUTPUT_DIR/test_concurrent_stderr_capture.log"
STDERR_TEST_EXIT_CODE=${PIPESTATUS[0]}
END_TIME=$(date +%s)
DURATION=$((END_TIME - START_TIME))

if [[ "$STDERR_TEST_EXIT_CODE" -eq 0 ]]; then
	printf '[%s] PASS: Concurrent failing-stderr capture tests completed successfully (%ds)\n' "$(date +%H:%M:%S)" "$DURATION"
else
	printf '[%s] FAIL: Concurrent failing-stderr capture tests failed with exit code %d (%ds)\n' "$(date +%H:%M:%S)" "$STDERR_TEST_EXIT_CODE" "$DURATION"
	OVERALL_EXIT_CODE=1
fi

# --- Run SWIG/C++ performance regression benchmarks (#1578-#1582) ---
echo ""
echo "[$(date +%H:%M:%S)] Running SWIG/C++ performance benchmarks..."
START_TIME=$(date +%s)
run_with_timeout "$TEST_TIMEOUT_SECONDS" python3 test_swig_perf.py --live-snmp --repeats 100 "$OUTPUT_DIR" 2>&1 | tee "$OUTPUT_DIR/test_swig_perf.log"
PERF_EXIT_CODE=${PIPESTATUS[0]}
END_TIME=$(date +%s)
DURATION=$((END_TIME - START_TIME))

if [[ "$PERF_EXIT_CODE" -eq 0 ]]; then
	printf '[%s] PASS: SWIG/C++ performance benchmarks completed successfully (%ds)\n' "$(date +%H:%M:%S)" "$DURATION"
else
	printf '[%s] FAIL: SWIG/C++ performance benchmarks failed with exit code %d (%ds)\n' "$(date +%H:%M:%S)" "$PERF_EXIT_CODE" "$DURATION"
	OVERALL_EXIT_CODE=1
fi

# --- Run SNMP get tests ---
echo ""
echo "[$(date +%H:%M:%S)] Running SNMP get tests..."
for i in 2 4 8 16 32; do
	echo "  - [$(date +%H:%M:%S)] test_snmp_get.py with $i processes"
	START_TIME=$(date +%s)
	run_with_timeout "$TEST_TIMEOUT_SECONDS" python3 test_snmp_get.py "$i" process 2>&1 | tee "$OUTPUT_DIR/test_snmp_get_${i}_process.log"
	STEP_RC=${PIPESTATUS[0]}
	END_TIME=$(date +%s)
	DURATION=$((END_TIME - START_TIME))
	echo "    Completed in ${DURATION}s (rc=${STEP_RC})"
	[[ "$STEP_RC" -ne 0 ]] && OVERALL_EXIT_CODE=1

	echo "  - [$(date +%H:%M:%S)] test_snmp_get.py with $i threads"
	START_TIME=$(date +%s)
	run_with_timeout "$TEST_TIMEOUT_SECONDS" python3 test_snmp_get.py "$i" thread 2>&1 | tee "$OUTPUT_DIR/test_snmp_get_${i}_thread.log"
	STEP_RC=${PIPESTATUS[0]}
	END_TIME=$(date +%s)
	DURATION=$((END_TIME - START_TIME))
	echo "    Completed in ${DURATION}s (rc=${STEP_RC})"
	[[ "$STEP_RC" -ne 0 ]] && OVERALL_EXIT_CODE=1
done
echo "[$(date +%H:%M:%S)] COMPLETED: SNMP get tests"

# 1-second cooldown between test phases
sleep 1

# --- Run SNMP walk tests ---
echo ""
echo "[$(date +%H:%M:%S)] Running SNMP walk tests..."
for i in 2 4 8 16 32; do
	echo "  - [$(date +%H:%M:%S)] test_snmp_walk.py with $i processes"
	START_TIME=$(date +%s)
	run_with_timeout "$TEST_TIMEOUT_SECONDS" python3 test_snmp_walk.py "$i" process 2>&1 | tee "$OUTPUT_DIR/test_snmp_walk_${i}_process.log"
	STEP_RC=${PIPESTATUS[0]}
	END_TIME=$(date +%s)
	DURATION=$((END_TIME - START_TIME))
	echo "    Completed in ${DURATION}s (rc=${STEP_RC})"
	[[ "$STEP_RC" -ne 0 ]] && OVERALL_EXIT_CODE=1

	echo "  - [$(date +%H:%M:%S)] test_snmp_walk.py with $i threads"
	START_TIME=$(date +%s)
	run_with_timeout "$TEST_TIMEOUT_SECONDS" python3 test_snmp_walk.py "$i" thread 2>&1 | tee "$OUTPUT_DIR/test_snmp_walk_${i}_thread.log"
	STEP_RC=${PIPESTATUS[0]}
	END_TIME=$(date +%s)
	DURATION=$((END_TIME - START_TIME))
	echo "    Completed in ${DURATION}s (rc=${STEP_RC})"
	[[ "$STEP_RC" -ne 0 ]] && OVERALL_EXIT_CODE=1
done
echo "[$(date +%H:%M:%S)] COMPLETED: SNMP walk tests"

# 1-second cooldown between test phases
sleep 1

# --- Run SNMP bulkwalk tests ---
echo ""
echo "[$(date +%H:%M:%S)] Running SNMP bulkwalk tests..."
for i in 2 4 8 16 32; do
	echo "  - [$(date +%H:%M:%S)] test_snmp_bulkwalk.py with $i processes"
	START_TIME=$(date +%s)
	run_with_timeout "$TEST_TIMEOUT_SECONDS" python3 test_snmp_bulkwalk.py "$i" process 2>&1 | tee "$OUTPUT_DIR/test_snmp_bulkwalk_${i}_process.log"
	STEP_RC=${PIPESTATUS[0]}
	END_TIME=$(date +%s)
	DURATION=$((END_TIME - START_TIME))
	echo "    Completed in ${DURATION}s (rc=${STEP_RC})"
	[[ "$STEP_RC" -ne 0 ]] && OVERALL_EXIT_CODE=1

	echo "  - [$(date +%H:%M:%S)] test_snmp_bulkwalk.py with $i threads"
	START_TIME=$(date +%s)
	run_with_timeout "$TEST_TIMEOUT_SECONDS" python3 test_snmp_bulkwalk.py "$i" thread 2>&1 | tee "$OUTPUT_DIR/test_snmp_bulkwalk_${i}_thread.log"
	STEP_RC=${PIPESTATUS[0]}
	END_TIME=$(date +%s)
	DURATION=$((END_TIME - START_TIME))
	echo "    Completed in ${DURATION}s (rc=${STEP_RC})"
	[[ "$STEP_RC" -ne 0 ]] && OVERALL_EXIT_CODE=1
done
echo "[$(date +%H:%M:%S)] COMPLETED: SNMP bulkwalk tests"

echo ""
echo "=========================================="
echo "All Integration Tests Completed"
echo "Ended at: $(date)"
echo "Results saved to: $OUTPUT_DIR"
echo "=========================================="
exit "$OVERALL_EXIT_CODE"