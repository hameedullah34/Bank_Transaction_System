// bank.h - shared accounts protected by mutexes
#ifndef BANK_H
#define BANK_H

#include <pthread.h>
#include <string>
#include <vector>
#include "logger.h"

enum class Status { OK, INVALID_ACCOUNT, INVALID_AMOUNT, INSUFFICIENT_FUNDS, SAME_ACCOUNT };

const char *statusText(Status s);

// Upper limit for one amount or balance (stops integer overflow).
const long long MAX_MONEY = 1000000000000LL;

class Bank {
public:
    Bank(int accountCount, long long openingBalance, Logger &logger);
    ~Bank();
    Bank(const Bank &) = delete;
    Bank &operator=(const Bank &) = delete;

    Status deposit(int account, long long amount, const std::string &who);
    Status withdraw(int account, long long amount, const std::string &who);
    Status transfer(int from, int to, long long amount, const std::string &who);

    long long balance(int account);   // returns -1 for an invalid account
    long long totalBalance();         // consistent snapshot of all accounts
    int size() const { return static_cast<int>(accounts_.size()); }

private:
    struct Account {
        long long balance;
        pthread_mutex_t lock;
    };
    bool valid(int account) const { return account >= 0 && account < size(); }

    std::vector<Account> accounts_;
    Logger &logger_;
};

#endif
