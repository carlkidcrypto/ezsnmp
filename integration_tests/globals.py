"""
A module that contains global variables and functions that are used in the integration tests.
"""

import faulthandler
import multiprocessing
import os
import secrets
import sys
import threading
from ezsnmp.session import Session
from os import getpid
from threading import get_native_id
from time import monotonic, sleep, time

_SYSTEM_RNG = secrets.SystemRandom()
_TEST_PRIV_SECONDARY = os.environ.get("EZSNMP_TEST_PRIV_SECONDARY", "priv_second")
_TEST_AUTH_SECONDARY = os.environ.get("EZSNMP_TEST_AUTH_SECONDARY", "auth_second")

SESS_V1_ARGS = {
    "version": "1",
    "hostname": "127.0.0.1",
    "port_number": "11161",
    "community": "public",
}

SESS_V2_ARGS = {
    "version": "2c",
    "hostname": "127.0.0.1",
    "port_number": "11161",
    "community": "public",
}

SESS_V3_MD5_DES_ARGS = {
    "version": "3",
    "hostname": "127.0.0.1",
    "port_number": "11161",
    "auth_protocol": "MD5",
    "security_level": "authPriv",
    "security_username": "initial_md5_des",
    "privacy_protocol": "DES",
    "privacy_passphrase": "priv_pass",
    "auth_passphrase": "auth_pass",
}

SESS_V3_MD5_AES_ARGS = {
    "version": "3",
    "hostname": "127.0.0.1",
    "port_number": "11161",
    "auth_protocol": "MD5",
    "security_level": "authPriv",
    "security_username": "initial_md5_aes",
    "privacy_protocol": "AES",
    "privacy_passphrase": "priv_pass",
    "auth_passphrase": "auth_pass",
}

SESS_V3_SHA_AES_ARGS = {
    "version": "3",
    "hostname": "127.0.0.1",
    "port_number": "11161",
    "auth_protocol": "SHA",
    "security_level": "authPriv",
    "security_username": "secondary_sha_aes",
    "privacy_protocol": "AES",
    "privacy_passphrase": _TEST_PRIV_SECONDARY,
    "auth_passphrase": _TEST_AUTH_SECONDARY,
}

SESS_V3_SHA_NO_PRIV_ARGS = {
    "version": "3",
    "hostname": "127.0.0.1",
    "port_number": "11161",
    "auth_protocol": "SHA",
    "security_level": "authNoPriv",
    "security_username": "secondary_sha_no_priv",
    "auth_passphrase": _TEST_AUTH_SECONDARY,
}

SESS_V3_MD5_NO_PRIV_ARGS = {
    "version": "3",
    "hostname": "127.0.0.1",
    "port_number": "11161",
    "auth_protocol": "MD5",
    "security_level": "authNoPriv",
    "security_username": "initial_md5_no_priv",
    "auth_passphrase": "auth_pass",
}


SESS_TYPES = [
    SESS_V1_ARGS,
    SESS_V2_ARGS,
    SESS_V3_MD5_DES_ARGS,
    SESS_V3_MD5_AES_ARGS,
    SESS_V3_SHA_AES_ARGS,
    SESS_V3_SHA_NO_PRIV_ARGS,
    SESS_V3_MD5_NO_PRIV_ARGS,
]
SESS_TYPES_NAMES = [
    "SESS_V1_ARGS",
    "SESS_V2_ARGS",
    "SESS_V3_MD5_DES_ARGS",
    "SESS_V3_MD5_AES_ARGS",
    "SESS_V3_SHA_AES_ARGS",
    "SESS_V3_SHA_NO_PRIV_ARGS",
    "SESS_V3_MD5_NO_PRIV_ARGS",
]

MAX_RETRIES = 25
MAX_TOTAL_RETRIES = 25
WORKER_TIMEOUT_SECONDS = float(os.environ.get("EZSNMP_WORKER_TIMEOUT_SECONDS", "60"))
JOIN_TIMEOUT_SECONDS = float(os.environ.get("EZSNMP_JOIN_TIMEOUT_SECONDS", "120"))

# Print SNMP information
PRINT_SNMP_INFO = False


# Define a function that will be executed in a separate process or thread
def worker(request_type: str):
    are_we_done = False
    deadline = monotonic() + WORKER_TIMEOUT_SECONDS
    total_retries = 0
    connection_error_counter = 0
    usm_unknown_security_name_counter = 0
    err_gen_ku_key_counter = 0
    netsnmp_parse_args_error_counter = 0
    unknown_oid_error_counter = 0
    no_hostname_specified_error_counter = 0
    generic_error_counter = 0

    while not are_we_done:
        if monotonic() >= deadline or total_retries >= MAX_TOTAL_RETRIES:
            print(
                f"\tWorker PID {getpid()} TID {get_native_id()} hit retry/time limit "
                f"(total_retries={total_retries}, timeout={WORKER_TIMEOUT_SECONDS}s)",
                file=sys.stderr,
                flush=True,
            )
            break
        try:
            # Give our SNMPD server some varing breathing room...
            sleep(_SYSTEM_RNG.uniform(0.0, 2.5))

            sess_type = secrets.randbelow(len(SESS_TYPES))
            sess = Session(**SESS_TYPES[sess_type])

            print(
                f"\tWorker using: sess_type - {SESS_TYPES_NAMES[sess_type]} with request_type - {request_type}. With PID: {getpid()} and TID: {get_native_id()}"
            )

            if request_type == "get":
                test = sess.get(["sysUpTime.0", "sysContact.0", "sysLocation.0"])

                # Access the result to ensure that the data is actually retrieved
                for item in test:
                    if PRINT_SNMP_INFO:
                        print(f"\t{item.oid} - {item.value}")

                del test

            elif request_type == "walk":
                test = sess.walk(".")

                # Access the result to ensure that the data is actually retrieved
                for item in test:
                    if PRINT_SNMP_INFO:
                        print(f"\t{item.oid} - {item.value}")

                del test

            elif request_type == "bulkwalk" and sess.version != "1":
                test = sess.bulk_walk(".")

                # Access the result to ensure that the data is actually retrieved
                for item in test:
                    if PRINT_SNMP_INFO:
                        print(f"\t{item.oid} - {item.value}")

                del test

            del sess
            are_we_done = True

        except Exception as e:
            total_retries += 1
            msg = str(e).lower()

            if (
                "timeout: no response from" in msg
                or "resource temporarily unavailable" in msg
                or "unknown host" in msg
            ):
                connection_error_counter += 1

                if connection_error_counter >= MAX_RETRIES:
                    are_we_done = True

            elif "usm unknown security name (no such user exists)" in msg:
                usm_unknown_security_name_counter += 1

                if usm_unknown_security_name_counter >= MAX_RETRIES:
                    are_we_done = True

            elif (
                "error generating a key (ku) from the supplied authentication pass phrase"
                in msg
            ):
                err_gen_ku_key_counter += 1

                if err_gen_ku_key_counter >= MAX_RETRIES:
                    are_we_done = True

            elif "netsnmp_parse_args_error" in msg:

                netsnmp_parse_args_error_counter += 1

                if netsnmp_parse_args_error_counter >= MAX_RETRIES:
                    are_we_done = True

            elif "unknown object identifier" in msg:
                unknown_oid_error_counter += 1

                if unknown_oid_error_counter >= MAX_RETRIES:
                    are_we_done = True

            elif "no hostname specified" in msg:
                no_hostname_specified_error_counter += 1

                if no_hostname_specified_error_counter >= MAX_RETRIES:
                    are_we_done = True

            else:
                # Count any unexpected error without aborting the worker loop
                generic_error_counter += 1
                # Helpful context for debugging
                try:
                    print(f"sess.args: {sess.args}")
                except Exception:
                    pass
                if generic_error_counter >= MAX_RETRIES:
                    are_we_done = True

    print(f"\tFor a worker with PID: {getpid()} and TID: {get_native_id()}")
    print(f"\t\tconnection_error_counter: {connection_error_counter}")
    print(f"\t\tusm_unknown_security_name_counter: {usm_unknown_security_name_counter}")
    print(f"\t\terr_gen_ku_key_counter: {err_gen_ku_key_counter}")
    print(f"\t\tnetsnmp_parse_args_error_counter: {netsnmp_parse_args_error_counter}")
    print(f"\t\tunknown_oid_error_counter: {unknown_oid_error_counter}")
    print(
        f"\t\tno_hostname_specified_error_counter: {no_hostname_specified_error_counter}"
    )
    print(f"\t\tgeneric_error_counter: {generic_error_counter}")


def run_workers(request_type: str, num_workers: int, type_of_execution: str) -> None:
    """Run SNMP worker threads or processes with bounded join timeouts and faulthandler."""
    faulthandler.enable(file=sys.stderr, all_threads=True)
    faulthandler.dump_traceback_later(
        JOIN_TIMEOUT_SECONDS, repeat=False, file=sys.stderr
    )

    start_time = time()
    join_deadline = monotonic() + JOIN_TIMEOUT_SECONDS
    timed_out = False

    try:
        if type_of_execution == "thread":
            threads = []
            for _ in range(num_workers):
                thread = threading.Thread(
                    target=worker, args=(request_type,), daemon=True
                )
                thread.start()
                threads.append(thread)

            print(
                f"multi_{type_of_execution}_snmp_{request_type}: - {num_workers} - Main {type_of_execution} executing",
                flush=True,
            )

            for thread in threads:
                remaining = max(0.0, join_deadline - monotonic())
                thread.join(timeout=remaining)
            alive = [t for t in threads if t.is_alive()]
            if alive:
                timed_out = True
                print(
                    f"ERROR: {len(alive)}/{num_workers} worker thread(s) timed out after "
                    f"{JOIN_TIMEOUT_SECONDS}s in multi_thread_snmp_{request_type}",
                    file=sys.stderr,
                    flush=True,
                )
                faulthandler.dump_traceback(file=sys.stderr, all_threads=True)

        elif type_of_execution == "process":
            processes = []
            for _ in range(num_workers):
                process = multiprocessing.Process(target=worker, args=(request_type,))
                process.start()
                processes.append(process)

            print(
                f"multi_{type_of_execution}_snmp_{request_type}: - {num_workers} - Main {type_of_execution} executing",
                flush=True,
            )

            for process in processes:
                remaining = max(0.0, join_deadline - monotonic())
                process.join(timeout=remaining)
            alive = [p for p in processes if p.is_alive()]
            if alive:
                timed_out = True
                print(
                    f"ERROR: {len(alive)}/{num_workers} worker process(es) timed out after "
                    f"{JOIN_TIMEOUT_SECONDS}s in multi_process_snmp_{request_type}; terminating",
                    file=sys.stderr,
                    flush=True,
                )
                for process in alive:
                    process.terminate()
                for process in alive:
                    process.join(timeout=5.0)
                    if process.is_alive():
                        process.kill()
                        process.join(timeout=2.0)

        else:
            raise ValueError(
                "Please specify 'thread' or 'process' as the second argument"
            )
    finally:
        faulthandler.cancel_dump_traceback_later()

    if timed_out:
        sys.exit(1)

    print(
        f"multi_{type_of_execution}_snmp_{request_type}: - {num_workers} - Main {type_of_execution} finished"
    )
    execution_time = time() - start_time
    print(
        f"multi_{type_of_execution}_snmp_{request_type}: - {num_workers} - Total execution time: {execution_time} seconds"
    )
