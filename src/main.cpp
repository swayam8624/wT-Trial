#include "OpsApplication.hpp"
#include "Database.hpp"
#include "Security.hpp"
#include "Executor.hpp"
#include <Wt/WServer.h>
#include <cstdlib>
#include <iostream>
#include <memory>

namespace {
std::string configured(const char* name,const char* fallback) {
    const char* value=std::getenv(name);
    return value && *value ? value : fallback;
}
}
int main(int argc,char** argv) {
    try {
        // Fail closed: no listener is opened until account data is valid.
        ops::Credentials credentials(configured("OPSFLOW_ACCOUNTS","data/accounts.txt"));
        ops::Database database(configured("OPSFLOW_DB","data/opsflow.db"));
        Wt::WServer server(argc,argv);
        ops::Executor executor(2);
        server.addEntryPoint(Wt::EntryPointType::Application,[&](const Wt::WEnvironment& env){
            return std::make_unique<ops::OpsApplication>(env,database,credentials,executor,server);
        });
        if (!server.start()) return 1;
        std::clog<<"OpsFlow ready\n";
        Wt::WServer::waitForShutdown();
        // Drain accepted work while the server and DB are still alive.
        executor.stop();
        server.stop();
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<"Startup failed: "<<e.what()<<'\n';
        return 1;
    }
}
