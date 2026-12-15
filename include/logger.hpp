#ifndef LCPROJECTS_TSUBAKI_LOGGER_HPP
#define LCPROJECTS_TSUBAKI_LOGGER_HPP

#include <string>

namespace tsubaki
{
#define LOG_LEVEL_LIST(X)                                                      \
    X(info, green, "INFO ")                                                    \
    X(warning, yellow, "WARNING")                                              \
    X(error, red, "ERROR")

enum class log_level
{
#define GEN_LOG_LEVEL_ENUM(name, x, y) name,
    LOG_LEVEL_LIST(GEN_LOG_LEVEL_ENUM)
#undef GEN_LOG_LEVEL_ENUM
};

namespace sgr
{
inline static constexpr const char *green = "\033[32m";
inline static constexpr const char *yellow = "\033[33m";
inline static constexpr const char *red = "\033[31m";
inline static constexpr const char *reset = "\033[0m";

void sgr_reset(int);
} // namespace sgr

class logger
{
  private:
    void (*previous)(int);

    logger();

  public:
    inline static bool enabled = true;

    inline static const logger &ins()
    {
        static logger result;
        return result;
    }

    void write(log_level level, const std::string &message) const;

    ~logger();
};
} // namespace tsubaki

#endif