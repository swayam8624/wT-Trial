#include "Security.hpp"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
namespace ops {
void requirePermission(Role r,Permission p) {
    if (!allowed(r,p)) throw std::invalid_argument("Permission denied.");
}
const char* roleName(Role r) noexcept {
    switch(r) {
        case Role::Admin:return "Administrator";
        case Role::Manager:return "Manager";
        case Role::Viewer:return "Viewer";
        default:return "Anonymous";
    }
}
namespace {
std::string unhex(const std::string& s,std::size_t bytes) {
    if(s.size()!=bytes*2) throw std::runtime_error("Invalid credential length");
    auto digit=[](char c)->unsigned {
        if(c>='0'&&c<='9')return c-'0';
        if(c>='a'&&c<='f')return c-'a'+10;
        if(c>='A'&&c<='F')return c-'A'+10;
        throw std::runtime_error("Invalid credential encoding");
    };
    std::string out(bytes,'\0');
    for(std::size_t i=0;i<bytes;++i)out[i]=static_cast<char>((digit(s[i*2])<<4)|digit(s[i*2+1]));
    return out;
}
bool validName(const std::string& s) {
    return !s.empty()&&s.size()<=64&&std::all_of(s.begin(),s.end(),[](unsigned char c){
        return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-';
    });
}
Role parseRole(const std::string& s) {
    if(s=="admin")return Role::Admin;
    if(s=="manager")return Role::Manager;
    if(s=="viewer")return Role::Viewer;
    throw std::runtime_error("Invalid account role");
}
// Use OpenSSL's password KDF and constant-time comparison, not custom crypto.
bool verify(const std::string& p,const std::string& salt,const std::string& hash) {
    unsigned char result[32]{};
    int ok=PKCS5_PBKDF2_HMAC(p.data(),static_cast<int>(p.size()),
        reinterpret_cast<const unsigned char*>(salt.data()),static_cast<int>(salt.size()),
        600000,EVP_sha256(),32,result);
    bool match=ok==1&&CRYPTO_memcmp(result,hash.data(),32)==0;
    OPENSSL_cleanse(result,32);
    return match;
}
}
Credentials::Credentials(const std::string& path):dummy_(16,'\0') {
    if(RAND_bytes(reinterpret_cast<unsigned char*>(dummy_.data()),16)!=1)
        throw std::runtime_error("Cannot initialise credentials");
    std::ifstream in(path);
    if(!in)throw std::runtime_error("Credential file missing; run scripts/provision.py");
    std::string line; bool admin=false;
    while(std::getline(in,line)) {
        if(line.empty()||line[0]=='#')continue;
        std::istringstream row(line);
        std::string n,r,s,h,extra;
        if(!(row>>n>>r>>s>>h)||(row>>extra)||!validName(n))
            throw std::runtime_error("Invalid credential record");
        auto role=parseRole(r);
        if(!accounts_.emplace(n,Account{role,unhex(s,16),unhex(h,32)}).second)
            throw std::runtime_error("Duplicate account");
        admin|=role==Role::Admin;
        if(accounts_.size()>1000)throw std::runtime_error("Too many accounts");
    }
    if(!admin)throw std::runtime_error("At least one administrator required");
}
bool Credentials::admit(const std::string& name) {
    std::lock_guard lock(mutex_);
    const auto now=Clock::now();
    auto reset=[&](Attempts& a){
        if(now-a.since>=std::chrono::minutes(1)){a.since=now;a.count=0;}
    };
    // Unknown names share one bucket: no attacker-controlled map growth.
    auto& local=attempts_[accounts_.contains(name)?name:""];
    reset(local);reset(global_);
    if(local.count>=5||global_.count>=30)return false;
    ++local.count;++global_.count;return true;
}
std::optional<Identity> Credentials::authenticate(const std::string& n,const std::string& p) {
    if(!validName(n)||p.size()>256||!admit(n))return {};
    auto it=accounts_.find(n);
    if(it==accounts_.end()){verify(p,dummy_,std::string(32,'\0'));return {};}
    if(!verify(p,it->second.salt,it->second.hash))return {};
    return Identity{n,it->second.role};
}
}
