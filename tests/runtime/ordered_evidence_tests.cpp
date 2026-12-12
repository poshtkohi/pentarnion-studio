#include "research/lean_replay.hpp"
#include "research/ordered_identity.hpp"

#include <filesystem>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
using penta::ordered::Json;
using penta::ordered::VerifyOptions;
namespace ordered=penta::ordered;
namespace lean=penta::lean;
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
std::string status(const Json& result) {return result.at("status").get<std::string>();}
void mathematicalChecks(const std::filesystem::path& modules) {
    VerifyOptions options;
    options.modules=modules;
    const auto hp=ordered::verify(ordered::fixture("quaternion","associator"),options);
    require(status(hp.at("exact"))=="proven"&&hp.at("exact").at("basis_tuples")==64,"Hamilton complete basis check");
    options.witness={2,3,1};
    const auto hn=ordered::verify(ordered::fixture("quaternion","commutator"),options);
    require(status(hn.at("exact"))=="disproved"&&hn.at("exact").at("witness")==options.witness,
        "Hamilton witness x=i,y=j,z=1");
    require(hn.at("exact").at("residual")==Json::parse(R"([["0","0"],["0","0"],["0","0"],["2","0"]])"),"Hamilton exact residual 2k");

    options.witness={2,3,3};
    const auto pn=ordered::verify(ordered::fixture("A_gamma_v1","associator"),options);
    require(status(pn.at("exact"))=="disproved"&&pn.at("exact").at("witness")==options.witness,
        "Pentarnion witness x=i,y=z=j");
    require(pn.at("exact").at("residual")==Json::parse(R"([["0","0"],["1","0"],["0","0"],["1/2","0"],["-1/2","0"]])"),
        "Pentarnion exact residual i+(k-ell)/2");
    options.witness.clear();
    const auto pp=ordered::verify(ordered::fixture("A_gamma_v1","polarization"),options);
    require(status(pp.at("exact"))=="proven"&&pp.at("exact").at("basis_tuples")==125,
        "Pentarnion polarization, all basis triples");
    const auto repeated=ordered::verify(ordered::fixture("A_gamma_v1","repeated"),options);
    require(status(repeated.at("exact"))=="unresolved"&&repeated.at("exact").at("basis_tuples")==0,
        "Repeated occurrence excludes multilinear certification");
    options.tupleLimit=1;
    const auto shortRun=ordered::verify(ordered::fixture("A_gamma_v1","polarization"),options);
    require(status(shortRun.at("exact"))=="unresolved","Verification limit must not certify an incomplete basis table");

    const auto original=ordered::fixture("quaternion","associator");
    const auto renamed=ordered::fromWords("quaternion",3,{{"7","(y*(z*x))"},{"-7","((y*z)*x)"}});
    require(ordered::normalizedGroup(original)==ordered::normalizedGroup(renamed),"Aliasing and sign/rescaling group correctly");
    for(const std::string_view target:{"quaternion","A_gamma_v1"}) {
        std::set<std::string> groups,forms;
        for(const auto& sample:ordered::corpus(target,false)){
            groups.insert(sample.group);forms.insert(ordered::normalizedGroup(sample.claim));
        }
        for(const auto& sample:ordered::corpus(target,true))
            require(!groups.contains(sample.group)&&!forms.contains(ordered::normalizedGroup(sample.claim)),"No group leakage");
        // The ranker only receives structural numeric fields for held-out data.
        const auto features=ordered::pack(ordered::corpus(target,true),options,false);
        require(features.labels.empty()&&!features.kind.empty(),"No held-out verifier labels in features");
    }
}
void leanChecks(const std::filesystem::path& modules,const std::filesystem::path& bundle,bool required) {
    VerifyOptions limits;
    limits.modules=modules;
    const auto hp=ordered::verify(ordered::fixture("quaternion","associator"),limits);
    const auto pp=ordered::verify(ordered::fixture("A_gamma_v1","polarization"),limits);
    limits.witness={2,3,3};
    const auto pn=ordered::verify(ordered::fixture("A_gamma_v1","associator"),limits);
    limits.witness={2,3,1};
    const auto hn=ordered::verify(ordered::fixture("quaternion","commutator"),limits);
    require(lean::render(hp).statement.find("Statement (n := 3) .quaternion")!=std::string::npos,"Trusted quantified Hamilton statement");
    require(lean::render(pn).source.find("refute .pentarnionGamma1 claimPolynomial (basisTuple 1 2 2)")!=std::string::npos,
        "Trusted ordered witness mapping");
    auto stale=pn;
    stale["nodes"][2]["right"]=1;
    require(status(lean::check(stale,bundle,60))=="invalid_evidence","Altered tree with stale evidence");
    auto wrongTable=pn;
    wrongTable["table_id"]="other";
    require(status(lean::check(wrongTable,bundle,60))=="invalid_evidence","Altered table");
    auto missing=pp;
    missing["exact"]["basis_tuples"]=124;
    require(status(lean::check(missing,bundle,60))=="invalid_evidence","Missing basis evidence");
    auto zero=pn;
    for(auto& coordinate:zero["exact"]["residual"]) coordinate={"0","0"};
    require(status(lean::check(zero,bundle,60))=="invalid_evidence","Zero residual cannot refute");
    if(!required) {
        require(status(lean::check(hp,bundle,60))=="unavailable","Absent Lean bundle preserves native evidence");
        return;
    }
    require(lean::info(bundle).at("usable")==true,"Bundled Lean path, sysroot and version");
    for(const auto& item:{hp,pp,pn,hn}) {
        const auto response=lean::check(item,bundle,180);
        if(status(response)!="lean_checked")std::cerr<<response.dump(2)<<'\n';
        require(status(response)=="lean_checked"&&!response.at("assumptions").get<std::string>().empty(),"Kernel audit");
    }
    auto wrongResidue=pn;
    wrongResidue["exact"]["residual"][1][0]="2";
    require(status(lean::check(wrongResidue,bundle,120))=="failed","Kernel rejects altered witness residue");
    require(status(lean::check(pp,bundle,0.000001))=="timeout","Bounded proof timeout");
    auto cancel=std::make_shared<std::atomic_bool>(true);
    require(status(lean::check(pp,bundle,120,cancel))=="cancelled","Cancellation before proof admission");
    require(status(pp.at("exact"))=="proven","Previous native exact verdict is preserved");
}
}
int main(int argc,char** argv) {
    try {
        require(argc==4,"Expected MODULES BUNDLE core|lean");
        const auto modules=std::filesystem::absolute(argv[1]);
        const auto bundle=std::filesystem::absolute(argv[2]);
        mathematicalChecks(modules);
        leanChecks(modules,bundle,std::string_view(argv[3])=="lean");
        std::cout<<"PASS ordered identity, portable evidence and "<<argv[3]<<" replay checks\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}

