#include "logger.hpp"
#include "exit_codes.hpp"
#include "utilities.hpp"

#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <unistd.h>

namespace tsubaki
{
namespace sgr
{
void sgr_reset(int)
{
#if defined(_WIN32)
    _write(2, reset, strlen(reset));
#else
    ::write(2, reset, strlen(reset));
#endif
    _Exit(TSUBAKI_TERMINATED);
}
} // namespace sgr

logger::logger()
{
    if (enabled)
        previous = std::signal(SIGINT, sgr::sgr_reset);
}

void logger::write(log_level level, const std::string &message) const
{
#define GEN_LOG_LEVEL_BRANCH(name, color, head_str)                            \
    if (enabled && level == log_level::name)                                   \
    {                                                                          \
        std::istringstream iss(message);                                       \
        std::ostringstream oss;                                                \
        std::string tmpstr;                                                    \
        while (std::getline(iss, tmpstr))                                      \
        {                                                                      \
            oss << '[' << sgr::color << head_str << sgr::reset << "] "         \
                << tmpstr << '\n';                                             \
        }                                                                      \
        osyncstream(std::cerr) << oss.str();                                   \
        return;                                                                \
    }
    LOG_LEVEL_LIST(GEN_LOG_LEVEL_BRANCH)
#undef GEN_LOG_LEVEL_BRANCH
}

logger::~logger()
{
    if (enabled)
        std::signal(SIGINT, previous);
}
} // namespace tsubaki