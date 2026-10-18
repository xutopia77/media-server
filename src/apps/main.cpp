#ifndef WIN32
#include <unistd.h>
#endif

#include <cstdio>
#include <string>

#include "MediaSrv.hpp"
#include "version.h"

int main(int argc, char const *argv[]) {
    if (argc == 2 && (std::string(argv[1]) == "-v" || std::string(argv[1]) == "--version")) {
        printf("%s\n", APP_VERSION_FULL);
        return 0;
    }
    std::string cfgfile = "./data/conf/full.json";
    //./media_server -r media_server -c ../conf/full.cfg
    if (argc == 3 && std::string(argv[1]) == "-c") {
        cfgfile = argv[2];
    }
    else {
        LOG_W("run default cfg file:%s", cfgfile.c_str());
    }
    LOG_I("%s", APP_VERSION_FULL);
    nsMedia::MediaSrv::Run(cfgfile);
    return 0;
}
