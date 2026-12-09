#include "OpsApplication.hpp"
#include "Database.hpp"
#include <Wt/WServer.h>
#include <cstdlib>
#include <iostream>
#include <memory>

// Initialise persistent storage once before accepting sessions. The database
// and its connection pool outlive every WApplication created by WRun.
int main(int argc, char** argv) {
    try {
        const char* configured = std::getenv("OPSFLOW_DB");
        ops::Database database(configured && *configured ? configured : "data/opsflow.db");
        return Wt::WRun(argc, argv, [&database](const Wt::WEnvironment& env) {
            return std::make_unique<ops::OpsApplication>(env, database);
        });
    } catch (const std::exception& error) {
        std::cerr << "Startup failed: " << error.what() << '\n';
        return 1;
    }
}
