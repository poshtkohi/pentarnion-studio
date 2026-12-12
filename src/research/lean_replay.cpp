#include "lean_replay.hpp"
#include "ode/native_internal.hpp"
#include "runtime/data_io.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <utility>

namespace penta::lean {
using ordered::Json;
namespace dataio=penta::runtime::dataio;
namespace {
namespace fs=std::filesystem;
constexpr std::string_view leanVersion="4.33.1";
constexpr std::string_view mathlibRevision="0df444a360eaa60ab8c11dca51a86af692955474";
constexpr std::string_view auditMarker="PENTA_LEAN_AUDIT_OK_V1 axioms=";

struct Bundle {
    fs::path sysroot, executable, imported;
    std::string version, mathlib, support;
};

std::string utf8(const fs::path& value) {
    const auto text=value.u8string();
    return {text.begin(),text.end()};
}

std::string_view strip(std::string_view value) {
    while(!value.empty()&&(value.front()==' '||value.front()=='\r'||value.front()=='\n'))value.remove_prefix(1);
    while(!value.empty()&&(value.back()==' '||value.back()=='\r'||value.back()=='\n'))value.remove_suffix(1);
    return value;
}

class Temporary {
public:
    Temporary() {
        std::random_device random;
        const auto temp=fs::temp_directory_path();
        for(unsigned i=0;i<32;++i) {
            auto next=temp/("penta-lean-"+std::to_string(random())+"-"+std::to_string(random()));
            if(fs::create_directory(next)) { path_=std::move(next); return; }
        }
        throw std::runtime_error("Cannot create a fresh private Lean work directory.");
    }
    ~Temporary() {
        std::error_code error;
        // This directory was created by this instance and stores only the
        // generated files for this one check.
        fs::remove(path_/"Claim.lean",error);
        fs::remove(path_,error);
    }
    Temporary(const Temporary&)=delete;
    const fs::path& path() const {return path_;}
private:
    fs::path path_;
};

Bundle installed(const fs::path& path) {
    const auto manifest=path/"penta-lean.json";
    if(!fs::is_regular_file(manifest))throw Unsupported("The optional Lean toolbox is absent.");
    dataio::Options limits;
    limits.maxFileBytes=16*1024*1024;
    const auto contents=Json::parse(dataio::readBytes(manifest,limits));
    if(contents.at("format")!="Pentarnion Lean private runtime v1" || contents.at("version")!=leanVersion ||
        contents.at("mathlib_revision")!=mathlibRevision || contents.at("lean_path")!="proof/lib/lean" ||
        (contents.at("support_version")!="1" && contents.at("support_version")!=1))
        throw std::runtime_error("The installed Lean bundle does not match Studio's pinned toolchain and proof support.");
#ifdef _WIN32
    const fs::path binary="bin/lean.exe";
#else
    const fs::path binary="bin/lean";
#endif
    const fs::path support="proof/lib/lean/PentarnionProof.olean";
    const auto& hashes=contents.at("files");
    for(const auto& relative:{binary,support}) {
        const auto file=path/relative;
        if(!fs::is_regular_file(file)||hashes.at(relative.generic_string())!=ode::detail::fileHash(file))
            throw std::runtime_error("Missing or changed private Lean dependency: "+relative.generic_string());
    }
    if(!fs::is_regular_file(path/"lib/lean/Init.olean")||
        !fs::is_regular_file(path/"proof/lib/lean/Mathlib/LinearAlgebra/Multilinear/Basis.olean"))
        throw std::runtime_error("The private Lean standard library or mathlib imports are incomplete.");
    return {path,path/binary,path/"proof/lib/lean",std::string(leanVersion),std::string(mathlibRevision),"1"};
}

std::string invoke(const Bundle& bundle,const std::vector<fs::path>& arguments,const fs::path& directory,
        double timeout,const std::shared_ptr<std::atomic_bool>& cancelled) {
    ode::NativeOptions options;
    options.compileTimeoutSeconds=timeout;
    options.cancellation=cancelled;
    return ode::detail::runBoundedTool(bundle.executable,arguments,directory,{bundle.imported,bundle.sysroot},options);
}

bool integerText(std::string_view n,bool allowNegative) {
    if(allowNegative&&!n.empty()&&n.front()=='-')n.remove_prefix(1);
    return !n.empty()&&n.size()<=60&&std::all_of(n.begin(),n.end(),[](char c){return c>='0'&&c<='9';});
}

std::string number(std::string_view exact) {
    const auto separator=exact.find('/');
    auto numerator=exact.substr(0,separator);
    if(!integerText(numerator,true)) throw InvalidEvidence("The proof supports signed rational constants only.");
    auto result="("+std::string(numerator)+" : ℚ)";
    if(separator!=exact.npos) {
        const auto denominator=exact.substr(separator+1);
        if(!integerText(denominator,false)||denominator.find_first_not_of('0')==denominator.npos)
            throw InvalidEvidence("An exact rational denominator must be positive.");
        result="("+result+" / "+std::string(denominator)+")";
    }
    return result;
}

unsigned basisId(const Json& value,unsigned bound) {
    if(!value.is_number_integer())
        throw InvalidEvidence("A basis substitution requires one-based integer indices.");
    const auto n=value.get<std::int64_t>();
    if(n<1||n>bound) throw InvalidEvidence("The witness does not belong to the declared ordered basis.");
    return static_cast<unsigned>(n-1);
}

std::string renderPolynomial(const ordered::Claim& claim) {
    std::vector<std::string> nodes;
    for(const auto& node:claim.nodes) {
        if(node.variable)nodes.push_back("(.var "+std::to_string(node.variable-1)+")");
        else nodes.push_back("(.mul "+nodes.at(node.left-1)+" "+nodes.at(node.right-1)+")");
    }
    std::string expression="[";
    for(const auto& term:claim.terms) {
        if(expression.size()>1)expression+=",\n  ";
        expression+="("+number(term.coefficient)+", "+nodes.at(term.root-1)+")";
    }
    return expression+"]";
}

std::string reportedResidual(const Json& residual,unsigned dim,unsigned& nonzero) {
    if(!residual.is_array()||residual.size()!=dim)
        throw InvalidEvidence("A negative certificate requires every exact residual coordinate.");
    std::string expression="fun k => match k.val with\n";
    nonzero=dim;
    for(unsigned coordinate=0;coordinate<dim;++coordinate) {
        const auto& entry=residual.at(coordinate);
        if(!entry.is_array()||entry.size()!=2)throw InvalidEvidence("An exact coordinate is a rational/radical pair.");
        const auto a=entry.at(0).get<std::string>(),b=entry.at(1).get<std::string>();
        if(dim==4&&b!="0")throw InvalidEvidence("The quaternion certificate uses only rational coefficients.");
        expression+="  | "+(coordinate+1==dim?std::string("_"):std::to_string(coordinate))+" => ("+number(a)+", "+number(b)+")\n";
        if(nonzero==dim&&(a!="0"||b!="0"))nonzero=coordinate;
    }
    if(nonzero==dim)throw InvalidEvidence("A zero residual cannot refute the universal equality.");
    return expression;
}

std::vector<std::string> audits(std::string_view output) {
    std::vector<std::string> decisions;
    for(std::size_t begin=0;begin<=output.size();) {
        const auto end=output.find('\n',begin);
        const auto line=strip(output.substr(begin,end==output.npos?output.npos:end-begin));
        const auto at=line.find(auditMarker);
        if(at!=line.npos)decisions.emplace_back(line.substr(at+auditMarker.size()));
        if(end==output.npos)break;
        begin=end+1;
    }
    return decisions;
}
}

std::filesystem::path bundlePath(const std::filesystem::path& executableDirectory) {
    return executableDirectory/"tools/lean";
}

Template render(const Json& evidence) {
    try {
        const auto claim=ordered::readClaim(evidence);
        if(claim.degree!=3||!ordered::multilinear(claim))
            throw Unsupported("Lean replay currently accepts exactly three distinct formal inputs, each linear in every monomial.");
        const auto& native=evidence.at("exact");
        const auto status=native.at("status").get<std::string>();
        if(status=="unresolved")throw Unsupported("Resolve an exact claim or obtain a nonzero exact witness before Lean replay.");
        const auto id=evidence.at("claim_id").get<std::string>();
        const std::string target=claim.algebra=="quaternion"?".quaternion":".pentarnionGamma1";
        const auto positive=status=="proven";
        if(!positive&&status!="disproved")throw InvalidEvidence("The native exact verdict is unrecognized.");
        const auto expression=renderPolynomial(claim);
        const auto statement=(positive?std::string{}:std::string("¬ "))+"Statement (n := 3) "+target+" "+expression;
        std::string source="-- Studio ordered claim "+id+"\n-- "+ordered::wordText(claim)+"\n"
            "import PentarnionProof\nopen PentarnionProof\n"
            "set_option maxRecDepth 50000\nset_option maxHeartbeats 12000000\n\n"
            "def claimPolynomial : Polynomial 3 := "+expression+"\n\n";
        if(positive) {
            if(!native.at("basis_tuples").is_number_integer()||
                native.at("basis_tuples")!=claim.dimension()*claim.dimension()*claim.dimension()||
                native.at("witness")!=Json::array()||native.at("residual")!=Json::array())
                throw InvalidEvidence("The positive native evidence does not report complete basis coverage.");
            source+="theorem checkedClaim : Statement "+target+" claimPolynomial :=\n"
                    "  certify "+target+" claimPolynomial (by decide +kernel) (by decide +kernel)\n"
                    "#studio_audit checkedClaim : "+statement+"\n";
        } else {
            const auto& witness=native.at("witness");
            if(!witness.is_array()||witness.size()!=3)throw InvalidEvidence("A negative record needs all three witness inputs.");
            std::string tuple="(basisTuple";
            for(const auto& n:witness)tuple+=" "+std::to_string(basisId(n,claim.dimension()));
            tuple+=")";
            unsigned nonzero=0;
            const auto reported=reportedResidual(native.at("residual"),claim.dimension(),nonzero);
            source+="def reported : ExactVec "+target+" := "+reported+"\n"
                    "theorem checkedResidual : exactResidual "+target+" claimPolynomial "+tuple+" = reported :=\n"
                    "  verifyResidual "+target+" claimPolynomial "+tuple+" reported (by decide +kernel)\n"
                    "#studio_audit checkedResidual : exactResidual "+target+" ("+expression+" : Polynomial 3)"+" "+tuple+" = ("+reported+")\n\n"
                    "theorem checkedClaim : ¬ Statement "+target+" claimPolynomial :=\n"
                    "  refute "+target+" claimPolynomial "+tuple+" "+std::to_string(nonzero)+" (by decide +kernel)\n"
                    "#studio_audit checkedClaim : "+statement+"\n";
        }
        return {id,statement,positive?"claim":"negation",source};
    } catch(const Json::exception& error) {throw InvalidEvidence(error.what());}
      catch(const std::invalid_argument& error) {throw InvalidEvidence(error.what());}
}

Json info(const std::filesystem::path& path,const std::shared_ptr<std::atomic_bool>& cancelled) {
    Json answer{{"installed",std::filesystem::is_regular_file(path/"penta-lean.json")},{"usable",false},
        {"status","unavailable"},{"binary",""},{"version",""},{"mathlib_revision",""},{"support_version",""},{"diagnostics",""}};
    try {
        const auto bundle=installed(path);
        Temporary directory;
        const auto version=invoke(bundle,{"--version"},directory.path(),20,cancelled);
        const auto prefix=invoke(bundle,{"--print-prefix"},directory.path(),20,cancelled);
        const auto prefixText=strip(prefix);
        const auto reported=std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(prefixText.data()),prefixText.size()));
        if(version.find("version "+bundle.version)==std::string::npos ||
            !std::filesystem::equivalent(reported,bundle.sysroot))
            throw std::runtime_error("The bundled Lean version or sysroot failed its pin check.");
        answer.update({{"usable",true},{"status","ready"},{"binary",utf8(bundle.executable)},
            {"version",bundle.version},{"mathlib_revision",bundle.mathlib},{"support_version",bundle.support}});
    } catch(const std::exception& error) {answer["diagnostics"]=error.what();}
    return answer;
}

Json check(const Json& evidence,const std::filesystem::path& path,double timeout,
          const std::shared_ptr<std::atomic_bool>& cancelled) {
    Json answer{{"status","failed"},{"claim_id",""},{"polarity",""},{"statement",""},{"source_sha256",""},
        {"version",""},{"mathlib_revision",""},{"support_version",""},{"assumptions",""},{"diagnostics",""},{"seconds",0.0}};
    const auto start=std::chrono::steady_clock::now();
    try {
        const auto proof=render(evidence);
        answer.update({{"claim_id",proof.claimId},{"polarity",proof.polarity},{"statement",proof.statement},
            {"source_sha256",ode::detail::sha256(proof.source)}});
        Bundle bundle;
        try {bundle=installed(path);}
        catch(const std::exception& error){
            answer["status"]="unavailable";
            throw std::runtime_error(error.what());
        }
        answer.update({{"version",bundle.version},{"mathlib_revision",bundle.mathlib},{"support_version",bundle.support}});
        Temporary directory;
        std::ofstream file(directory.path()/"Claim.lean",std::ios::binary);
        file.write(proof.source.data(),static_cast<std::streamsize>(proof.source.size()));
        file.close();
        if(!file)
            throw std::runtime_error("Cannot write the generated Lean theorem.");
        const auto output=invoke(bundle,{"Claim.lean"},directory.path(),timeout,cancelled);
        const auto decisions=audits(output);
        if(decisions.size()!=(proof.polarity=="negation"?2u:1u))
            throw std::runtime_error("Lean did not report successful audits of the expected theorem types and axiom policy. "+output);
        answer["status"]="lean_checked";
        answer["diagnostics"]=output;
        std::string axioms;
        for(const auto& decision:decisions) {
            if(!axioms.empty())axioms+=" | ";
            axioms+=decision;
        }
        answer["assumptions"]=std::move(axioms);
    } catch(const Unsupported& error){
        answer["status"]="unsupported";answer["diagnostics"]=error.what();
    } catch(const InvalidEvidence& error){
        answer["status"]="invalid_evidence";answer["diagnostics"]=error.what();
    } catch(const ode::OdeError& error) {
        if(cancelled&&cancelled->load(std::memory_order_relaxed))answer["status"]="cancelled";
        else if(std::string(error.what()).find("timed out")!=std::string::npos)answer["status"]="timeout";
        answer["diagnostics"]=error.what();
    } catch(const std::exception& error) {answer["diagnostics"]=error.what();}
    answer["seconds"]=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    return answer;
}
}

