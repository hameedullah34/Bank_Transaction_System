# Bank Account Transaction System (CSC322, Project 22)

Multithreaded C++ bank using pthreads: one thread per customer, one mutex per
account, deadlock-free transfers and a timestamped transaction log.

## Run on Ubuntu (virtual machine)

1. Copy the zip into the VM (shared folder, or download it inside the VM).
2. Open a terminal in that folder and run:

       sudo apt update && sudo apt install -y build-essential unzip
       unzip Bank_Transaction_System.zip
       cd Bank_Transaction_System
       bash setup.sh

## Commands

| Command | What it does |
|---|---|
| `make` | Build |
| `./bank` | ATM menu (accounts 0-4, each starts with Rs.10000) |
| `./bank sim 10 20` | 10 customer threads, 20 operations each |
| `./bank race` | Race condition with and without a mutex |
| `make test` | 11 test cases |
| `cat transactions.log` | View the log (appends across runs) |
| `make clean` | Delete binaries and logs |

## Layout

    include/       headers
    src/           source code
    tests/         automated tests
    docs/          design document, report, diagrams
    test_results/  captured output (setup.sh overwrites it with yours)
    VIVA_PREP.md   study notes (do not submit)

## Before submitting

- Fill in section, instructor and date in both documents.
- Replace the screenshot placeholders in the report with your own.
- Export both documents to PDF if your instructor asks for PDF.
- Push to GitHub or upload to the LMS, whichever is required.
