#include "OpsApplication.hpp"
#include <Wt/WServer.h>
#include <memory>

// WRun starts the HTTP connector. Wt invokes the factory for each new
// application session, not for every button click or HTTP request.
int main(int argc, char** argv) {
    return Wt::WRun(argc, argv, [](const Wt::WEnvironment& env) {
        return std::make_unique<ops::OpsApplication>(env);
    });
}
