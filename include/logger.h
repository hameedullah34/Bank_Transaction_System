// logger.h - thread-safe, timestamped transaction log
#ifndef LOGGER_H
#define LOGGER_H

#include <pthread.h>
#include <cstdio>
#include <string>

class Logger {
public:
    explicit Logger(const std::string &path);
    ~Logger();
    Logger(const Logger &) = delete;
    Logger &operator=(const Logger &) = delete;

    void write(const std::string &message);
    bool isOpen() const { return file_ != nullptr; }

private:
    FILE *file_;
    pthread_mutex_t lock_;
};

#endif
