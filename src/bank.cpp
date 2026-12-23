#include "bank.h"

const char *statusText(Status s) {
    switch (s) {
        case Status::OK:                 return "SUCCESS";
        case Status::INVALID_ACCOUNT:    return "FAILED: invalid account";
        case Status::INVALID_AMOUNT:     return "FAILED: invalid amount";
        case Status::INSUFFICIENT_FUNDS: return "FAILED: insufficient funds";
        case Status::SAME_ACCOUNT:       return "FAILED: same account";
    }
    return "UNKNOWN";
}

Bank::Bank(int accountCount, long long openingBalance, Logger &logger)
    : accounts_(accountCount), logger_(logger) {
    for (Account &a : accounts_) {
        a.balance = openingBalance;
        pthread_mutex_init(&a.lock, nullptr);
    }
}

Bank::~Bank() {
    for (Account &a : accounts_) pthread_mutex_destroy(&a.lock);
}

static std::string acc(int i) { return "A" + std::to_string(i); }

Status Bank::deposit(int account, long long amount, const std::string &who) {
    std::string entry = who + " DEPOSIT " + acc(account) + " Rs." + std::to_string(amount);
    if (!valid(account)) {
        logger_.write(entry + " -> " + statusText(Status::INVALID_ACCOUNT));
        return Status::INVALID_ACCOUNT;
    }
    Account &a = accounts_[account];
    Status s = Status::OK;

    pthread_mutex_lock(&a.lock);      // critical section starts
    if (amount <= 0 || amount > MAX_MONEY - a.balance) s = Status::INVALID_AMOUNT;
    else a.balance += amount;
    logger_.write(entry + " -> " + statusText(s) + " | balance=" + std::to_string(a.balance));
    pthread_mutex_unlock(&a.lock);    // critical section ends
    return s;
}

Status Bank::withdraw(int account, long long amount, const std::string &who) {
    std::string entry = who + " WITHDRAW " + acc(account) + " Rs." + std::to_string(amount);
    if (!valid(account)) {
        logger_.write(entry + " -> " + statusText(Status::INVALID_ACCOUNT));
        return Status::INVALID_ACCOUNT;
    }
    Account &a = accounts_[account];
    Status s = Status::OK;

    pthread_mutex_lock(&a.lock);
    // The check and the subtraction MUST happen under the same lock.
    if (amount <= 0) s = Status::INVALID_AMOUNT;
    else if (amount > a.balance) s = Status::INSUFFICIENT_FUNDS;
    else a.balance -= amount;
    logger_.write(entry + " -> " + statusText(s) + " | balance=" + std::to_string(a.balance));
    pthread_mutex_unlock(&a.lock);
    return s;
}

Status Bank::transfer(int from, int to, long long amount, const std::string &who) {
    std::string entry = who + " TRANSFER " + acc(from) + "->" + acc(to) + " Rs." + std::to_string(amount);
    Status s = Status::OK;
    if (!valid(from) || !valid(to)) s = Status::INVALID_ACCOUNT;
    else if (from == to) s = Status::SAME_ACCOUNT;
    if (s != Status::OK) {
        logger_.write(entry + " -> " + statusText(s));
        return s;
    }

    // Deadlock prevention: every thread locks the lower account number first,
    // so a circular wait can never form.
    int first = from < to ? from : to;
    int second = from < to ? to : from;
    pthread_mutex_lock(&accounts_[first].lock);
    pthread_mutex_lock(&accounts_[second].lock);

    Account &src = accounts_[from];
    Account &dst = accounts_[to];
    if (amount <= 0) s = Status::INVALID_AMOUNT;
    else if (amount > src.balance) s = Status::INSUFFICIENT_FUNDS;
    else if (amount > MAX_MONEY - dst.balance) s = Status::INVALID_AMOUNT;
    else {
        src.balance -= amount;
        dst.balance += amount;
    }
    logger_.write(entry + " -> " + statusText(s) + " | from=" + std::to_string(src.balance) +
                  " to=" + std::to_string(dst.balance));

    pthread_mutex_unlock(&accounts_[second].lock);
    pthread_mutex_unlock(&accounts_[first].lock);
    return s;
}

long long Bank::balance(int account) {
    if (!valid(account)) return -1;
    pthread_mutex_lock(&accounts_[account].lock);
    long long b = accounts_[account].balance;
    pthread_mutex_unlock(&accounts_[account].lock);
    return b;
}

long long Bank::totalBalance() {
    // Lock all accounts in the same ascending order used by transfer().
    for (Account &a : accounts_) pthread_mutex_lock(&a.lock);
    long long total = 0;
    for (Account &a : accounts_) total += a.balance;
    for (Account &a : accounts_) pthread_mutex_unlock(&a.lock);
    return total;
}
