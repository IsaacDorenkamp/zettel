#include <clocale>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <cstdlib>

#include "argparse/argparse.hpp"
#include "ansi.hpp"
#include "commands.hpp"
#include "logging.hpp"
#include "meta.hpp"

using namespace std;
using namespace zettel;

std::filesystem::path get_root_path() {
#ifndef NDEBUG
    std::filesystem::path tmp_path("/tmp/zettel");
    if (!std::filesystem::is_directory(tmp_path)) {
        std::filesystem::create_directory(tmp_path);
    }
    return tmp_path;
#else
    return std::filesystem::current_path();
#endif
}

struct Version {
    uint8_t major;
    uint8_t minor;
    uint8_t patch;

    bool operator>(const Version& other) const {
        if (major > other.major) {
            return true;
        } else if (major < other.major) {
            return false;
        }
        if (minor > other.minor) {
            return true;
        } else if (minor < other.minor) {
            return false;
        }
        if (patch > other.patch) {
            return true;
        }
        return false;
    }

    bool operator==(const Version& other) const {
        return major == other.major && minor == other.minor && patch == other.patch;
    }

    bool operator!=(const Version& other) const {
        return !(*this == other);
    }

    bool operator>=(const Version& other) const {
        return (*this == other) || (*this > other);
    }

    bool operator<(const Version& other) const {
        return !(*this >= other);
    }

    bool operator<=(const Version& other) const {
        return !(*this > other);
    }

    static optional<Version> parse(string s) {
        Version result;
        stringstream current;
        int phase = 0;
        unsigned long value;
        for (char c : s) {
            if (c == '.') {
                if (phase == 2) return nullopt;
                else {
                    try {
                        value = stoul(current.str());
                    } catch (const std::exception& exc) {
                        return nullopt;
                    }
                    switch (phase) {
                    case 0:
                        result.major = value;
                        break;
                    case 1:
                        result.minor = value;
                        break;
                    default:
                        break;
                    }
                }
                current.str("");
                phase++;
                continue;
            }
            current << c;
        }
        if (phase != 2) return nullopt;
        try {
            value = stoul(current.str());
        } catch (const std::exception& exc) {
            return nullopt;
        }
        result.patch = value;
        return result;
    }
};

static const Version APP_VERSION = *Version::parse(ZETTEL_VERSION);
static const set<Version> BW_COMPATIBLE = {
    Version{0, 0, 1},
    Version{0, 0, 2},
    Version{1, 0, 0},
    Version{1, 0, 1},
    Version{1, 1, 0},
    Version{1, 2, 0},
    Version{1, 3, 0},
    Version{1, 3, 1},
    Version{1, 3, 2}
};

int main(int argc, char **argv) {
    setlocale(LC_ALL, "");

    logs::putHandler("default", make_shared<logs::StreamLogHandler>(&cout, true));

    argparse::ArgumentParser program("zettel", ZETTEL_VERSION);
    program.add_argument("--quiet", "-q").flag().help("Only outputs the minimal information requested for a command, with no visible success messages. Error messages are still printed to stderr.");

    argparse::ArgumentParser init_cmd("init");
    init_cmd.add_description("Initialize a local Zettelkasten.");

    argparse::ArgumentParser new_cmd("new");
    new_cmd.add_argument("title").required().help("The title of the new Zettel.");
    new_cmd.add_argument("--tag", "-t")
        .default_value<vector<string>>({})
        .append()
        .help("A tag which is used to identify the Zettel.");
    new_cmd.add_argument("--noedit").flag().help("If specified, create the Zettel without any content instead of immediately editing.");
    new_cmd.add_argument("--stdin").flag().help("If specified, get input from standard input instead of opening the editor program.");
    new_cmd.add_argument("--report").flag().help("If specified, write unformatted information about the created note to standard output. Writes three lines: the ID, the title, and a comma-separated list of tags.");
    new_cmd.add_description("Create a new Zettel.");

    argparse::ArgumentParser list_cmd("list");
    list_cmd.add_argument("--plain").flag().help("When set, output will not contain ANSI escape codes.");

    argparse::ArgumentParser search_cmd("search");
    search_cmd.add_argument("term").required().help("The term to search against.");
    search_cmd.add_argument("--type", "-t").choices("tag", "title", "text").default_value("tag").help("The field to search against. Can search by tag (exact), title (similar), or (full) text (similar).");
    search_cmd.add_argument("--sensitive", "-s").flag().help("When set, the search will be case-sensitive. Otherwise, case is ignored.");
    search_cmd.add_argument("--plain").flag().help("When set, output will not contain ANSI escape codes.");
    search_cmd.add_description("Search for Zettels by tag, title, or text.");

    argparse::ArgumentParser edit_cmd("edit");
    edit_cmd.add_argument("id").scan<'u', uint32_t>().required().help("The ID of the Zettel to edit.");
    edit_cmd.add_argument("--title").help("The new title for this Zettel.");
    edit_cmd.add_argument("--details-only", "-d").flag().help("Do not update the body of the Zettel, only its details (e.g. title).");
    edit_cmd.add_argument("--stdin").flag().help("Instead of opening an editor to modify the body of the Zettel, use the input from standard input.");
    edit_cmd.add_argument("--tag", "-t")
        .default_value<vector<string>>({})
        .append()
        .help("A tag which should be added to the Zettel.");
    edit_cmd.add_argument("--notag", "-n")
        .default_value<vector<string>>({})
        .append()
        .help("A tag which should be removed from the Zettel.");
    edit_cmd.add_argument("--strict").choices("none", "add", "remove", "all").default_value("none").help("Strict mode. Strict mode for 'add' causes the edit to fail if one of the"
        " tags specified already exists on this Zettel. Strict mode for 'remove' causes the edit to fail if one of the tags marked for removal with --notag/-n does not exist on"
        "this Zettel. 'none' disables strict mode, and 'all' enables strict mode for both 'add' and 'remove'.");
    edit_cmd.add_description("Edit a Zettel by ID.");

    argparse::ArgumentParser delete_cmd("delete");
    delete_cmd.add_argument("id").scan<'u', uint32_t>().required().help("The ID of the Zettel to delete.");
    delete_cmd.add_argument("--force", "-f").flag().help("Guarantee the deletion of the Zettel, even if others refer to it.");
    delete_cmd.add_description("Delete a Zettel. By default, this command will fail with an error if other Zettels refer to the specified Zettel.");

    argparse::ArgumentParser view_cmd("view");
    view_cmd.add_argument("id").scan<'u', uint32_t>().required().help("The ID of the Zettel to view.");
    view_cmd.add_description("View a Zettel, with features to swiftly navigate through the collection via references.");

    argparse::ArgumentParser check_cmd("check");
    check_cmd.add_description("Ensure that the database and the file structure are in sync.");

    argparse::ArgumentParser meta_cmd("meta");
    meta_cmd.add_argument("field").choices("title", "tags").required().help("The field to inspect.");
    meta_cmd.add_argument("id").scan<'u', uint32_t>().required().help("The ID of the Zettel to inspect.");
    meta_cmd.add_description("Print a single detail about a Zettel.");

    argparse::ArgumentParser read_cmd("read");
    read_cmd.add_argument("id").scan<'u', uint32_t>().required().help("The ID of the Zettel to inspect.");
    read_cmd.add_argument("--format", "-f").choices("plain", "ansi").default_value("plain").help("The format in which to print the Zettel.");
    read_cmd.add_description("Print the contents of a Zettel.");

    program.add_subparser(init_cmd);
    program.add_subparser(new_cmd);
    program.add_subparser(list_cmd);
    program.add_subparser(search_cmd);
    program.add_subparser(edit_cmd);
    program.add_subparser(delete_cmd);
    program.add_subparser(view_cmd);
    program.add_subparser(check_cmd);
    program.add_subparser(meta_cmd);
    program.add_subparser(read_cmd);

    filesystem::path root = get_root_path();
    std::shared_ptr<sql::SQLite> db = make_shared<sql::SQLite>((root / ".zettel" / "struct.db").c_str());
    cmd::Context ctx{
        .root = root,
        .dotdir = root / ".zettel",
        .db = db,
        .index = make_unique<Index>(db)
    };

    try {
        program.parse_args(argc, argv);
    } catch (const std::exception& exc) {
        cerr << exc.what() << endl;
        return EXIT_FAILURE;
    }

    bool quiet = program.get<bool>("--quiet");
    try {
        if (!program.is_subcommand_used("init")) {
            // init is the only subcommand which doesn't require the database to exist
            if (!std::filesystem::is_directory(ctx.dotdir) || !db->valid())
                throw cmd::CommandException(fmt("No Zettelkasten is initialized in %s.", ctx.root.c_str()));
            map<string, string> zettelmeta = zettel::meta::read(ctx.dotdir / "META");
            string version = zettelmeta["version"];
            if (version.empty()) {
                logs::warn("No version specified in META. Assuming compatibility.");
            } else {
                optional<Version> parsed = Version::parse(version);
                if (parsed) {
                    if (*parsed != APP_VERSION) {
                        if (BW_COMPATIBLE.find(*parsed) != BW_COMPATIBLE.end()) {
                            // update version in META
                            zettelmeta["version"] = ZETTEL_VERSION;
                            meta::write(ctx.dotdir / "META", zettelmeta);
                        } else {
                            throw cmd::CommandException(fmt("META specifies a version (%s) which is not compatible with this version of Zettel (%s)", version.c_str(), ZETTEL_VERSION));
                        }
                    }
                } else {
                    throw cmd::CommandException(fmt("META specifies malformed version %s", version.c_str()));
                }
            }
        }
        if (program.is_subcommand_used("init")) {
            cmd::initialize(ctx);
            if (!quiet) cout << ansi::block("Successfully").foreground(ansi::Color::GREEN).bold(true) << " initialized Zettelkasten at "
                << ansi::block(ctx.root.string()).bold(true).italic(true) << endl;
        } else if (program.is_subcommand_used("new")) {
            cmd::NewOptions opts{
                new_cmd.get<string>("title"),
                new_cmd.get<vector<string>>("--tag"),
                !new_cmd.get<bool>("--noedit"),
                new_cmd.get<bool>("--stdin"),
                new_cmd.get<bool>("--report")
            };
            unique_ptr<Zettel> z = cmd::make_new(ctx, opts);
            if (!quiet) cout << ansi::block("Created").foreground(ansi::Color::GREEN).bold(true) << " Zettel "
                << ansi::block(fmt("%u", z->id())) << endl;
        } else if (program.is_subcommand_used("list")) {
            cmd::ListOptions opts{
                list_cmd.get<bool>("--plain")
            };
            cmd::list(ctx, opts);
        }else if (program.is_subcommand_used("search")) {
            cmd::SearchType type;
            string cmdType = search_cmd.get<string>("--type");
            bool caseSensitive = search_cmd.get<bool>("--sensitive");
            if (cmdType.compare("tag") == 0) {
                type = cmd::SearchType::Tag;
            } else if (cmdType.compare("title") == 0) {
                type = cmd::SearchType::Title;
            } else {
                // == text
                type = cmd::SearchType::FullText;
            }
            cmd::SearchOptions opts{
                type,
                search_cmd.get<string>("term"),
                caseSensitive,
                search_cmd.get<bool>("--plain")
            };
            size_t nresults = cmd::search(ctx, opts);
            if (!quiet) cout << ansi::block("Found ").italic(true) << ansi::block(
                    std::to_string(nresults)
                ).bold(true).italic(true).foreground(nresults == 0 ? ansi::Color::RED : ansi::Color::WHITE)
                << ansi::block(" result" + string(nresults != 1 ? "s" : "")).italic(true) << endl;
        } else if (program.is_subcommand_used("edit")) {
            string strict = edit_cmd.get<string>("--strict");
            bool allStrict = strict.compare("all") == 0;
            cmd::EditOptions opts{
                edit_cmd.get<uint32_t>("id"),
                edit_cmd.present<string>("title"),
                edit_cmd.get<bool>("--details-only"),
                edit_cmd.get<bool>("--stdin"),
                edit_cmd.get<vector<string>>("--tag"),
                edit_cmd.get<vector<string>>("--notag"),
                strict.compare("add") == 0 || allStrict,
                strict.compare("remove") == 0 || allStrict
            };
            unique_ptr<Zettel> zet = cmd::edit(ctx, opts);
            if (!quiet) cout << ansi::block("Updated ").italic(true) << ansi::block(zet->title()).bold(true) << endl;
        } else if (program.is_subcommand_used("delete")) {
            cmd::DeleteOptions opts{
                delete_cmd.get<uint32_t>("id"),
                delete_cmd.get<bool>("--force")
            };
            cmd::remove(ctx, opts);
            if (!quiet) cout << ansi::block("Deleted ").foreground(ansi::Color::RED).bold(true) << "Zettel " <<
                ansi::block(std::to_string(opts.id)).bold(true) << "" << endl;
        } else if (program.is_subcommand_used("view")) {
            cmd::ViewOptions opts{
                view_cmd.get<uint32_t>("id"),
                true
            };
            cmd::view(ctx, opts);
        } else if (program.is_subcommand_used("check")) {
            uint32_t issues = cmd::check(ctx);
            if (!quiet) {
                if (!issues) cout << "Found " << ansi::block("no issues").foreground(ansi::Color::GREEN).bold(true) << '!' << endl;
                else cout << "Found " << ansi::block(zettel::fmt("%u issue%s", issues, issues > 1 ? "s" : "")).foreground(ansi::Color::RED).bold(true) << '.' << endl;
            }
            if (issues) return EXIT_FAILURE;
        } else if (program.is_subcommand_used("meta")) {
            cmd::MetaOptions opts{
                cmd::MetaType::Title,
                meta_cmd.get<uint32_t>("id")
            };
            string type = meta_cmd.get<string>("field");
            if (type.compare("tags") == 0)
                opts.type = cmd::MetaType::Tags;
            cmd::meta(ctx, opts);
        } else if (program.is_subcommand_used("read")) {
            cmd::ReadOptions opts{
                read_cmd.get<uint32_t>("id"),
                DisplayMode::ASCII
            };
            if (read_cmd.get<string>("--format").compare("ansi") == 0)
                opts.format = DisplayMode::ANSI;
            cmd::read(ctx, opts);
        }
        else throw cmd::CommandException("No command specified.");
    } catch (const std::exception& exc) {
        cerr << ansi::block("ERROR ").foreground(ansi::Color::RED).bold(true) << exc.what() << endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
