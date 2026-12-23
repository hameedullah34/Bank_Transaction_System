// Bank Account Transaction System - CSC322 Operating Systems
// Usage: ./bank          (ATM menu)
//        ./bank sim [customers] [operations]
//        ./bank race     (race condition demonstration)
#include <pthread.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include "bank.h"

static const char *LOG_FILE = "transactions.log";

// ---------- Simulation: one thread per customer ----------
struct Customer {
    Bank *bank;
    int id;
    int operations;
    long long deposited = 0;
    long long withdrawn = 0;
    int ok = 0;
    int failed = 0;
};

static void *customerThread(void *arg) {
    Customer *c = static_cast<Customer *>(arg);
    std::mt19937 rng(1000 + c->id);   // fixed seed: repeatable amounts
    std::uniform_int_distribution<int> type(0, 2);
    std::uniform_int_distribution<int> money(100, 3000);
    std::uniform_int_distribution<int> pick(0, c->bank->size() - 1);
    std::string who = "Customer-" + std::to_string(c->id);

    for (int i = 0; i < c->operations; ++i) {
        int t = type(rng);
        int from = pick(rng);
        long long amount = money(rng);
        Status s;
        if (t == 0) {
            s = c->bank->deposit(from, amount, who);
            if (s == Status::OK) c->deposited += amount;
        } else if (t == 1) {
            s = c->bank->withdraw(from, amount, who);
            if (s == Status::OK) c->withdrawn += amount;
        } else {
            int to = (from + 1 + pick(rng) % (c->bank->size() - 1)) % c->bank->size();
            s = c->bank->transfer(from, to, amount, who);
        }
        if (s == Status::OK) c->ok++;
        else c->failed++;
    }
    return nullptr;
}

static int runSimulation(int count, int operations) {
    Logger logger(LOG_FILE);
    if (!logger.isOpen()) { std::cerr << "Cannot open log file\n"; return 1; }
    Bank bank(5, 10000, logger);
    long long start = bank.totalBalance();

    std::vector<Customer> customers(count);
    std::vector<pthread_t> threads(count);
    int created = 0;
    for (int i = 0; i < count; ++i) {
        customers[i].bank = &bank;
        customers[i].id = i + 1;
        customers[i].operations = operations;
        if (pthread_create(&threads[i], nullptr, customerThread, &customers[i]) != 0) {
            std::cerr << "Could not create thread " << i + 1 << "\n";
            break;
        }
        ++created;
    }
    for (int i = 0; i < created; ++i) pthread_join(threads[i], nullptr);

    long long in = 0, out = 0;
    int ok = 0, failed = 0;
    for (int i = 0; i < created; ++i) {
        in += customers[i].deposited;
        out += customers[i].withdrawn;
        ok += customers[i].ok;
        failed += customers[i].failed;
    }
    long long expected = start + in - out;
    long long actual = bank.totalBalance();

    std::cout << "Customer threads : " << created << "\n"
              << "Transactions     : " << ok + failed << " (" << ok << " ok, " << failed << " rejected)\n"
              << "Opening total    : Rs." << start << "\n"
              << "Deposited        : Rs." << in << "\n"
              << "Withdrawn        : Rs." << out << "\n"
              << "Expected total   : Rs." << expected << "\n"
              << "Actual total     : Rs." << actual << "\n"
              << (expected == actual ? "RESULT: CONSISTENT (no money lost or created)\n"
                                     : "RESULT: INCONSISTENT\n");
    for (int i = 0; i < bank.size(); ++i)
        std::cout << "  Account A" << i << " : Rs." << bank.balance(i) << "\n";
    std::cout << "Log written to " << LOG_FILE << "\n";
    return (expected == actual && created == count) ? 0 : 1;
}

// ---------- Race condition demonstration ----------
struct RaceData {
    long long balance = 1000;
    bool useLock = false;
    pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    pthread_barrier_t barrier;
};
struct RaceArg { RaceData *data; int id; };

static void *raceWithdraw(void *p) {
    RaceArg *arg = static_cast<RaceArg *>(p);
    RaceData *d = arg->data;
    pthread_barrier_wait(&d->barrier);           // start both threads together
    if (d->useLock) pthread_mutex_lock(&d->lock);

    if (d->balance >= 800) {                     // 1. check
        std::printf("  Thread %d: check passed (balance=%lld)\n", arg->id, d->balance);
        usleep(100000);                          // widen the race window
        d->balance -= 800;                       // 2. act
        std::printf("  Thread %d: withdrew Rs.800\n", arg->id);
    } else {
        std::printf("  Thread %d: rejected (balance=%lld)\n", arg->id, d->balance);
    }

    if (d->useLock) pthread_mutex_unlock(&d->lock);
    return nullptr;
}

static void raceRound(bool useLock) {
    RaceData data;
    data.useLock = useLock;
    pthread_barrier_init(&data.barrier, nullptr, 2);
    pthread_t t[2];
    RaceArg args[2] = {{&data, 1}, {&data, 2}};
    for (int i = 0; i < 2; ++i) pthread_create(&t[i], nullptr, raceWithdraw, &args[i]);
    for (int i = 0; i < 2; ++i) pthread_join(t[i], nullptr);
    std::printf("  Final balance: Rs.%lld\n\n", data.balance);
    pthread_barrier_destroy(&data.barrier);
}

static int runRaceDemo() {
    std::printf("Opening balance Rs.1000, two threads each withdraw Rs.800\n\n");
    std::printf("WITHOUT mutex (deliberately unsafe):\n");
    raceRound(false);
    std::printf("WITH mutex:\n");
    raceRound(true);
    return 0;
}

// ---------- Interactive ATM menu ----------
// Reads one whole number. Exits cleanly on end of input.
static long long readNumber(const std::string &prompt) {
    std::string line;
    while (true) {
        std::cout << prompt << std::flush;
        if (!std::getline(std::cin, line)) { std::cout << "\n"; std::exit(0); }
        try {
            size_t used = 0;
            long long value = std::stoll(line, &used);
            if (used == line.size()) return value;
        } catch (const std::exception &) {}
        std::cout << "Please enter a whole number.\n";
    }
}

// Account numbers outside int range are mapped to -1 (invalid).
static int readAccount(const std::string &prompt) {
    long long v = readNumber(prompt);
    return (v >= 0 && v < 1000) ? static_cast<int>(v) : -1;
}

static int runMenu() {
    Logger logger(LOG_FILE);
    if (!logger.isOpen()) { std::cerr << "Cannot open log file\n"; return 1; }
    Bank bank(5, 10000, logger);
    const std::string who = "ATM-User";

    while (true) {
        std::cout << "\n===== ATM (accounts 0-4) =====\n"
                  << "1. Check balance\n2. Deposit\n3. Withdraw\n4. Transfer\n0. Exit\n";
        long long choice = readNumber("Choice: ");
        if (choice == 0) break;
        if (choice < 1 || choice > 4) { std::cout << "Invalid choice.\n"; continue; }

        int a = readAccount("Account: ");
        if (choice == 1) {
            long long b = bank.balance(a);
            if (b < 0) std::cout << statusText(Status::INVALID_ACCOUNT) << "\n";
            else std::cout << "Balance: Rs." << b << "\n";
        } else if (choice == 2) {
            long long amt = readNumber("Amount: ");
            std::cout << statusText(bank.deposit(a, amt, who)) << "\n";
        } else if (choice == 3) {
            long long amt = readNumber("Amount: ");
            std::cout << statusText(bank.withdraw(a, amt, who)) << "\n";
        } else {
            int to = readAccount("To account: ");
            long long amt = readNumber("Amount: ");
            std::cout << statusText(bank.transfer(a, to, amt, who)) << "\n";
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    std::string mode = argc > 1 ? argv[1] : "menu";
    if (mode == "menu") return runMenu();
    if (mode == "race") return runRaceDemo();
    if (mode == "sim") {
        int customers = argc > 2 ? std::atoi(argv[2]) : 10;
        int operations = argc > 3 ? std::atoi(argv[3]) : 20;
        if (customers < 1 || customers > 500 || operations < 1 || operations > 10000) {
            std::cerr << "customers: 1-500, operations: 1-10000\n";
            return 1;
        }
        return runSimulation(customers, operations);
    }
    std::cerr << "Usage: " << argv[0] << " [menu | sim [customers] [operations] | race]\n";
    return 1;
}
