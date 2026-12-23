#include <pthread.h>
#include <cstdio>
#include "bank.h"

static int passed = 0, failed = 0;
static void check(const char *name, bool ok) {
    std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", name);
    ok ? ++passed : ++failed;
}

struct Job { Bank *bank; int from, to; };

static void *depositMany(void *p) {
    Job *j = static_cast<Job *>(p);
    for (int i = 0; i < 1000; ++i) j->bank->deposit(j->from, 1, "T");
    return nullptr;
}
static void *transferMany(void *p) {
    Job *j = static_cast<Job *>(p);
    for (int i = 0; i < 1000; ++i) j->bank->transfer(j->from, j->to, 1, "T");
    return nullptr;
}

int main() {
    Logger log("test_transactions.log");
    {
        Bank b(2, 1000, log);
        check("TC01 valid deposit", b.deposit(0, 500, "T") == Status::OK && b.balance(0) == 1500);
        check("TC02 valid withdrawal", b.withdraw(0, 300, "T") == Status::OK && b.balance(0) == 1200);
        check("TC03 valid transfer", b.transfer(0, 1, 200, "T") == Status::OK &&
              b.balance(0) == 1000 && b.balance(1) == 1200);
        check("TC04 overdraw rejected (edge)",
              b.withdraw(0, 1001, "T") == Status::INSUFFICIENT_FUNDS && b.balance(0) == 1000);
        check("TC05 withdraw exact balance (edge)",
              b.withdraw(0, 1000, "T") == Status::OK && b.balance(0) == 0);
        check("TC06 zero and negative amounts rejected (edge)",
              b.deposit(0, 0, "T") == Status::INVALID_AMOUNT &&
              b.withdraw(1, -5, "T") == Status::INVALID_AMOUNT);
        check("TC07 invalid account rejected (edge)",
              b.deposit(9, 10, "T") == Status::INVALID_ACCOUNT && b.balance(-1) == -1);
        check("TC08 transfer to same account rejected (edge)",
              b.transfer(1, 1, 10, "T") == Status::SAME_ACCOUNT);
        check("TC09 oversized amount rejected (edge)",
              b.deposit(1, MAX_MONEY, "T") == Status::INVALID_AMOUNT && b.balance(1) == 1200);
    }
    {
        Bank b(1, 0, log);
        pthread_t t[8];
        Job j{&b, 0, 0};
        for (auto &x : t) pthread_create(&x, nullptr, depositMany, &j);
        for (auto &x : t) pthread_join(x, nullptr);
        check("TC10 8 threads x 1000 deposits, no lost update", b.balance(0) == 8000);
    }
    {
        Bank b(2, 10000, log);
        pthread_t x, y;
        Job ab{&b, 0, 1}, ba{&b, 1, 0};
        pthread_create(&x, nullptr, transferMany, &ab);
        pthread_create(&y, nullptr, transferMany, &ba);
        pthread_join(x, nullptr);
        pthread_join(y, nullptr);
        check("TC11 opposite transfers: no deadlock, money conserved", b.totalBalance() == 20000);
    }
    std::printf("\n%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
