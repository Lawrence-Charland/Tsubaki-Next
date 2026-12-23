#include "cmdline.hpp"
#include "argparser.hpp"
#include "logger.hpp"
#include "utilities.hpp"

#include <ostream>
#include <string>

namespace tsubaki
{
void error_prompt(std::ostream &os, ap_instance &cmdline, bool ignore_redundant,
                  bool hint)
{
    for (auto &err : cmdline.errors())
    {
        if (err.second == argparser::ap_result::invalid_arguments)
        {
            if (!ignore_redundant)
                logger::ins().write(log_level::error,
                                    "Invalid argument: \'" + err.first + "\'.");
            continue;
        }
        logger::ins().write(
            log_level::error, argparser::describe(err.second) + ": " +
                                  [&cmdline, &err]()
                                  {
                                      auto &entry = cmdline.entry(err.first);
                                      if (entry.explanations.empty())
                                          return entry.name;
                                      return entry.explanations.at(0);
                                  }() +
                                  ".");
    }
    if (hint)
    {
        const std::string self = from_fs_path(
            to_fs_path(std::string(cmdline.argv_zero())).filename());
        logger::ins().write(log_level::info,
                            "Try \'" + self +
                                " --help\' for more information.");
    }
}

using namespace argparser;

ap_instance def_args()
{
    // clang-format off
    return ap_instance(
        {
            ap_entry(
                cmdline_entry::provider,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,"--provider"},
                    {ap_defkey::long_name,"provider"},
                    {ap_defkey::no_variadic,""},
                }
            ),
            ap_entry(
                cmdline_entry::subcmd,
                ap_type::positional,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,"subcommand"},
                    {ap_defkey::min_positional_count,"1"},
                    {ap_defkey::max_positional_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::record_arg,
                ap_type::option,
                {
                    {ap_defkey::explanations,"-r or --record"},
                    {ap_defkey::long_name,"record"},
                    {ap_defkey::short_name,"r"},
                }
            ),
            ap_entry(
                cmdline_entry::help,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,"-h or --help"},
                    {ap_defkey::long_name,"help"},
                    {ap_defkey::short_name,"h"},
                }
            ),
            ap_entry(
                cmdline_entry::version,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,"-V or --version"},
                    {ap_defkey::long_name,"version"},
                    {ap_defkey::short_name,"V"},
                }
            ),
            ap_entry(
                cmdline_entry::list_alg,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,"-a or --algorithm"},
                    {ap_defkey::long_name,"algorithm"},
                    {ap_defkey::short_name,"a"},
                }
            ),
            ap_entry(
                cmdline_entry::comp,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,"-C or --completions"},
                    {ap_defkey::long_name,"completions"},
                    {ap_defkey::short_name,"C"},
                }
            ),ap_entry(
                cmdline_entry::no_dpf,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,"--restrict or --no-dpf"},
                    {ap_defkey::long_name,"no-dpf,restrict"},
                }
            ),
            ap_entry(
                cmdline_entry::key_file,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::sum_keyed},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"-K or --key-file"},
                    {ap_defkey::long_name,"key-file"},
                    {ap_defkey::short_name,"K"},
                    {ap_defkey::max_value_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::text,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::sum},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"-T or --text"},
                    {ap_defkey::long_name,"text"},
                    {ap_defkey::short_name,"T"},
                }
            ),
            ap_entry(
                cmdline_entry::key,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::sum_keyed},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"-k or --key"},
                    {ap_defkey::long_name,"key"},
                    {ap_defkey::short_name,"k"},
                    {ap_defkey::max_value_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::threads,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::sum},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"-t or --thread"},
                    {ap_defkey::long_name,"thread"},
                    {ap_defkey::short_name,"t"},
                    {ap_defkey::max_value_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::output,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::sum},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::group, cmdline_group::cmp},
                    {ap_defkey::explanations,"-o or --output"},
                    {ap_defkey::long_name,"output"},
                    {ap_defkey::short_name,"o"},
                    {ap_defkey::max_value_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::verbose,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::sum},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"-v or --verbose"},
                    {ap_defkey::long_name,"verbose"},
                    {ap_defkey::short_name,"v"},
                }
            ),
            #if defined (_WIN32)
            ap_entry(
                cmdline_entry::crlf,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::sum},
                    {ap_defkey::explanations,"--crlf"},
                    {ap_defkey::long_name,"crlf"},
                }
            ),
            #endif
            ap_entry(
                cmdline_entry::prescan,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::sum},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"--prescan or --test"},
                    {ap_defkey::long_name,"prescan,test"},
                    {ap_defkey::max_repetition,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::excludes,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::sum_greedy},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::explanations,"-e or --exclude"},
                    {ap_defkey::long_name,"exclude"},
                    {ap_defkey::short_name,"e"},
                }
            ),
            ap_entry(
                cmdline_entry::lists,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::sum_greedy},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::explanations,"-l or --list"},
                    {ap_defkey::long_name,"list"},
                    {ap_defkey::short_name,"l"},
                }
            ),
            ap_entry(
                cmdline_entry::follow_symlinks,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::sum},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::explanations,"-s, --allow-symlinks or --follow-symlinks"},
                    {ap_defkey::long_name,"follow-symlinks,allow-symlinks"},
                    {ap_defkey::short_name,"s"},
                }
            ),
            ap_entry(
                cmdline_entry::force_rescan,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::sum},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::explanations,"-f or --force-rescan"},
                    {ap_defkey::long_name,"force-rescan"},
                    {ap_defkey::short_name,"f"},
                }
            ),
            ap_entry(
                cmdline_entry::algorithm,
                ap_type::positional,
                {
                    {ap_defkey::group, cmdline_group::sum},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::explanations,"algorithm"},
                    {ap_defkey::min_positional_count,"1"},
                    {ap_defkey::max_positional_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::files,
                ap_type::positional,
                {
                    {ap_defkey::group, cmdline_group::sum_greedy},
                    {ap_defkey::group, cmdline_group::sum_all},
                    {ap_defkey::explanations,"files or directories"},
                }
            ),
            ap_entry(
                cmdline_entry::use_algo,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"-u or --use-algo"},
                    {ap_defkey::long_name,"use-algo"},
                    {ap_defkey::short_name,"u"},
                    {ap_defkey::max_value_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::to_verify,
                ap_type::positional,
                {
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"checksum result to verify"},
                    {ap_defkey::min_positional_count,"1"},
                    {ap_defkey::max_positional_count,"1"},
                }
            ),ap_entry(
                cmdline_entry::show_command,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"--show-cmd"},
                    {ap_defkey::long_name,"show-cmd"},
                }
            ),
            ap_entry(
                cmdline_entry::extra_args,
                ap_type::positional,
                {
                    {ap_defkey::group, cmdline_group::verify},
                    {ap_defkey::explanations,"more arguments for checksum"},
                }
            ),
            ap_entry(
                cmdline_entry::canonical,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::cmp},
                    {ap_defkey::explanations,"-c or --canonical"},
                    {ap_defkey::long_name,"canonical"},
                    {ap_defkey::short_name,"c"},
                }
            ),
            ap_entry(
                cmdline_entry::to_compare,
                ap_type::positional,
                {
                    {ap_defkey::group, cmdline_group::cmp},
                    {ap_defkey::explanations,"the two file lists to compare"},
                    {ap_defkey::min_positional_count,"2"},
                    {ap_defkey::max_positional_count,"2"},
                }
            ),
            ap_entry(
                cmdline_entry::algo_to_info,
                ap_type::positional,
                {
                    {ap_defkey::group, cmdline_group::algo_info},
                    {ap_defkey::explanations,"the algorithm to inquire"},
                    {ap_defkey::min_positional_count,"1"},
                    {ap_defkey::max_positional_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::prev,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::__complete},
                    {ap_defkey::explanations,"--prev"},
                    {ap_defkey::long_name,"prev"},
                    {ap_defkey::max_value_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::context,
                ap_type::positional,
                {
                    {ap_defkey::group, cmdline_group::__complete},
                    {ap_defkey::explanations,"context words"},
                }
            ),
        }
    );
    //clang-format on
}
} // namespace tsubaki