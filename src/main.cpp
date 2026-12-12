#include "components/bar.hpp"
#include "components/cli.hpp"
#include "components/command_line.hpp"
#include "components/config.hpp"
#include "components/config_parser.hpp"
#include "components/controller.hpp"
#include "ipc/ipc.hpp"
#include "utils/cli_help.hpp"
#include "utils/env.hpp"
#include "utils/inotify.hpp"
#include "utils/process.hpp"
#include "x11/connection.hpp"

using namespace polybar;
using namespace eventloop;

int main(int argc, char** argv) {
  const command_line::options opts{cli::polybar_options()};

  unsigned char exit_code{EXIT_SUCCESS};
  bool reload{false};

  logger& logger{const_cast<decltype(logger)>(logger::make(loglevel::NOTICE))};

  try {
    //==================================================
    // Parse command line arguments
    //==================================================
    string scriptname{argv[0]};
    vector<string> args{argv + 1, argv + argc};

    // --help, -h, help [TOPIC]: no config, no X
    if (auto topic = cli::help_topic("polybar", args)) {
      return cli::print_help("polybar", *topic);
    }
    // -- ends the switches (polybar -- help runs a bar named help)
    auto dashdash = std::find(args.begin(), args.end(), "--");
    if (dashdash != args.end()) {
      args.erase(dashdash);
    }

    command_line::parser::make_type cli{command_line::parser::make(move(scriptname), move(opts))};
    cli->process_input(args);

    if (cli->has("quiet")) {
      logger.verbosity(loglevel::ERROR);
    } else if (cli->has("log")) {
      logger.verbosity(logger::parse_verbosity(cli->get("log")));
    }

    if (cli->has("version")) {
      print_build_info(version_details(args));
      return EXIT_SUCCESS;
    } else if (cli->has("completion")) {
      fputs(cli::completion("polybar", cli->get("completion")).c_str(), stdout);
      return EXIT_SUCCESS;
    }

    // the config file: -c, else the first of the default paths that exists
    auto config_path = [&]() {
      string path = cli->has("config") ? cli->get("config") : file_util::get_config_path();
      if (path.empty()) {
        throw application_error("Define configuration using --config=PATH");
      }
      return path;
    };

    //==================================================
    // List bars, keys and modules (no X needed; used by the completions)
    //==================================================
    if (cli->has("list-bars") || cli->has("list-keys") || cli->has("list-modules") || cli->has("list-actions")) {
      if (!cli->has("log") && !cli->has("quiet")) {
        logger.verbosity(loglevel::WARNING);
      }
      if (cli->has("list-bars")) {
        for (const auto& name : config_parser{logger, config_path()}.section_names("bar/")) {
          printf("%s\n", name.c_str());
        }
        return EXIT_SUCCESS;
      }
      // the actions of BAR's modules, or of every [module/NAME] (any bar reads the module sections)
      if (cli->has("list-actions")) {
        auto bars = config_parser{logger, config_path()}.section_names("bar/");
        if (bars.empty()) {
          throw application_error("The config file contains no bar.");
        }
        config conf = config_parser{logger, config_path()}.parse(cli->has(0) ? cli->get(0) : bars.front());
        auto names = cli->has(0) ? conf.modules() : config_parser{logger, config_path()}.section_names("module/");
        for (const auto& line : cli::action_lines(conf, names)) {
          printf("%s\n", line.c_str());
        }
        return EXIT_SUCCESS;
      }
      // every [module/NAME] when no bar is named: bars may take their lists from the environment
      if (cli->has("list-modules") && !cli->has(0)) {
        for (const auto& name : config_parser{logger, config_path()}.section_names("module/")) {
          printf("%s\n", name.c_str());
        }
        return EXIT_SUCCESS;
      }
      // no bar for --list-keys: the config's only bar, or an error naming them
      config conf = config_parser{logger, config_path()}.parse(cli->get(0));
      for (const auto& item : cli->has("list-keys") ? conf.keys(conf.section()) : conf.modules()) {
        printf("%s\n", item.c_str());
      }
      return EXIT_SUCCESS;
    }

    loop loop{};

    //==================================================
    // Connect to X server
    //==================================================
    auto xcb_error = 0;
    auto xcb_screen = 0;
    auto xcb_connection = xcb_connect(nullptr, &xcb_screen);

    if (xcb_connection == nullptr) {
      throw application_error("A connection to X could not be established...");
    } else if ((xcb_error = xcb_connection_has_error(xcb_connection))) {
      throw application_error("X connection error... (what: " + connection::error_str(xcb_error) + ")");
    }

    connection& conn{connection::make(xcb_connection, xcb_screen)};
    conn.ensure_event_mask(conn.root(), XCB_EVENT_MASK_PROPERTY_CHANGE);

    //==================================================
    // List available XRandR entries
    //==================================================
    if (cli->has("list-monitors") || cli->has("list-all-monitors")) {
      bool purge_clones = !cli->has("list-all-monitors");
      auto monitors = randr_util::get_monitors(conn, true, purge_clones);
      for (auto&& mon : monitors) {
        if (mon->output == XCB_NONE) {
          printf("%s: %ix%i+%i+%i (no output%s)\n", mon->name.c_str(), mon->w, mon->h, mon->x, mon->y,
              mon->primary ? ", primary" : "");
        } else {
          printf("%s: %ix%i+%i+%i%s\n", mon->name.c_str(), mon->w, mon->h, mon->x, mon->y,
              mon->primary ? " (primary)" : "");
        }
      }
      return EXIT_SUCCESS;
    }

    //==================================================
    // Load user configuration
    //==================================================
    string confpath;

    // Make sure a bar name is passed in
    if (cli->has(1)) {
      fprintf(stderr, "Unrecognized argument \"%s\"; see %s --help\n", cli->get(1).c_str(), argv[0]);
      return EXIT_FAILURE;
    }

    confpath = config_path();
    if (!cli->has("config") && string_util::ends_with(confpath, "/config")) {
      logger::make().warn("Naming your configuration file 'config' is deprecated, the expected name is 'config.ini'.");
    }

    string barname;
    if (cli->has(0)) {
      barname = cli->get(0);
    }

    config_parser parser{logger, move(confpath)};
    config conf = parser.parse(move(barname));

    //==================================================
    // Dump requested data
    //==================================================
    if (cli->has("dump")) {
      printf("%s\n", conf.get(conf.section(), cli->get("dump")).c_str());
      return EXIT_SUCCESS;
    }
    if (cli->has("print-wmname")) {
      printf("%s\n", bar::make(loop, conf, true)->settings().wmname.c_str());
      return EXIT_SUCCESS;
    }

    //==================================================
    // Create controller and run application
    //==================================================
    unique_ptr<ipc::ipc> ipc{};

    if (conf.get(conf.section(), "enable-ipc", false)) {
      try {
        ipc = ipc::ipc::make(loop);
      } catch (const std::exception& e) {
        ipc.reset();
        logger.err("Disabling IPC channels due to error: %s", e.what());
      }
    }

    auto ctrl = controller::make((bool)ipc, loop, conf);

    if (!ctrl->run(cli->has("stdout"), cli->get("png"), cli->has("reload"))) {
      reload = true;
    }
  } catch (const exception& err) {
    logger.err("Uncaught exception, shutting down: %s", err.what());
    exit_code = EXIT_FAILURE;
  }

  logger.info("Waiting for spawned processes to end");
  while (process_util::notify_childprocess()) {
    ;
  }

  if (reload) {
    logger.info("Re-launching application...");
    process_util::exec(move(argv[0]), move(argv));
  }

  logger.info("Reached end of application...");
  return exit_code;
}
