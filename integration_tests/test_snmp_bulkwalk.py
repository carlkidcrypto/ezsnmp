"""
This script is used to test the performance of the SNMP bulkwalk operation using threads and processes.
"""

import sys
from globals import run_workers

if __name__ == "__main__":
    if len(sys.argv) <= 1:
        raise ValueError(
            "Please specify the number of processes/threads as the first argument"
        )
    if len(sys.argv) <= 2:
        raise ValueError("Please specify 'thread' or 'process' as the second argument")

    run_workers("bulkwalk", int(sys.argv[1]), sys.argv[2])
