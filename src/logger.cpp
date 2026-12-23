#include "logger.h"
#include <ctime>

Logger::Logger(const std::string &path) : file_(std::fopen(path.c_str(), "a")) {
    pthread_mutex_init(&lock_, nullptr);
}

Logger::~Logger() {
    if (file_) std::fclose(file_);
    pthread_mutex_destroy(&lock_);
}

void Logger::write(const std::string &message) {
    if (!file_) return;
    pthread_mutex_lock(&lock_);

    timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    tm local;
    localtime_r(&now.tv_sec, &local);
    char stamp[32];
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", &local);

    std::fprintf(file_, "[%s.%03ld] %s\n", stamp, now.tv_nsec / 1000000L, message.c_str());
    std::fflush(file_);
    pthread_mutex_unlock(&lock_);
}
