#include "Security.hpp"
#include "Executor.hpp"
#include "OrderService.hpp"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <openssl/evp.h>
using namespace ops;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void denied(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("Expected denial");}
int main(){
    try{
        Role role=Role::Anonymous;
        MemoryOrderRepository repo;
        OrderService service(repo,role);
        denied([&]{service.list();});
        denied([&]{service.create("Test","Customer");});
        role=Role::Admin;
        const auto row=service.create("Test","Customer");
        role=Role::Viewer;
        check(service.find(row.id).has_value(),"Viewer read");
        denied([&]{service.advance(row.id);});
        denied([&]{service.edit(row.id,"Changed","Customer");});
        denied([&]{service.remove(row.id);});
        check(!allowed(Role::Manager,Permission::Directory),"Manager directory denial");
        check(allowed(Role::Manager,Permission::Inventory),"Manager inventory");
        role=Role::Manager;
        service.advance(row.id);
        check(service.find(row.id)->status==Status::Active,"Manager write");
        // Known salt for test fixture only; provisioning uses secure randomness.
        auto path=std::filesystem::temp_directory_path()/("ops-auth-"+std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
        struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove(p,ec);}} cleanup{path};
        unsigned char digest[32]{},salt[16]{};
        const std::string password="test-only-password";
        check(PKCS5_PBKDF2_HMAC(password.data(),static_cast<int>(password.size()),salt,16,600000,EVP_sha256(),32,digest)==1,"KDF");
        {std::ofstream out(path);out<<"admin admin "<<std::string(32,'0')<<" ";
         constexpr char hex[]="0123456789abcdef";
         for(auto b:digest)out<<hex[b>>4]<<hex[b&15];
         out<<"\n";}
        Credentials auth(path.string());
        check(!auth.authenticate("missing",password),"Unknown account");
        check(!auth.authenticate("admin","wrong"),"Wrong password");
        auto identity=auth.authenticate("admin",password);
        check(identity&&identity->role==Role::Admin,"Correct password");
        for(int i=0;i<3;++i)check(!auth.authenticate("admin","wrong"),"Wrong password");
        check(!auth.authenticate("admin",password),"Throttle");
        std::atomic<int> done{0};
        Executor executor(2);
        for(int i=0;i<12;++i)check(executor.submit([&]{++done;}),"Submit");
        executor.stop();
        check(done==12,"Drain accepted jobs");
        check(!executor.submit([]{}),"Reject after stop");
        std::cout<<"Security and executor checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
