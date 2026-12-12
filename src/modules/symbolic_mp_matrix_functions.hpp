#pragma once

#include "symbolic_core.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <numeric>

namespace penta::symbolic::core {

namespace mp_entire {
using Json=nlohmann::json;

constexpr std::size_t realBlockLimit=16;

Json complexExponentialBlock(ScalarContext&,const Matrix& input,unsigned digits);

struct Function {
    std::string_view name;
    unsigned order;
    unsigned phiOrder;
    bool circular;
    bool hyperbolic;
};

inline Function identify(std::string_view name) {
    constexpr std::array<std::string_view,3> prefixes{"frechet_","second_frechet_","third_frechet_"};
    unsigned order=0;
    for(std::size_t i=0;i<prefixes.size();++i)
        if(name.starts_with(prefixes[i])) {
            name.remove_prefix(prefixes[i].size());
            order=static_cast<unsigned>(i+1);
            break;
        }
    const auto phiOrder=name.size()==4&&name.starts_with("phi")&&name[3]>='1'&&name[3]<='6'?
        static_cast<unsigned>(name[3]-'0'):0u;
    const bool circular=name=="sin"||name=="cos";
    const bool hyperbolic=name=="sinh"||name=="cosh";
    if(name!="exp"&&!phiOrder&&!circular&&!hyperbolic)
        throw Error(1,"Use exp, sin, cos, sinh, cosh or phi1 through phi6, optionally with a Fréchet derivative prefix.");
    return {name,order,phiOrder,circular,hyperbolic};
}

inline Matrix jetBlock(ScalarContext& c,const Matrix& input,const std::vector<Matrix>& directions,
                       const std::vector<std::size_t>& permutation,unsigned phiOrder) {
    const auto n=input.size(),diagonalBlocks=permutation.size()+1;
    const auto size=(diagonalBlocks+phiOrder)*n;
    Matrix result(size,std::vector<Expr>(size,c.integer(0)));
    for(std::size_t block=0;block<diagonalBlocks;++block)
        for(std::size_t i=0;i<n;++i)for(std::size_t j=0;j<n;++j) {
            c.tick();
            result[block*n+i][block*n+j]=input[i][j];
            if(block<permutation.size())
                result[block*n+i][(block+1)*n+j]=directions[permutation[block]][i][j];
        }
    for(std::size_t block=permutation.size();block<permutation.size()+phiOrder;++block)
        for(std::size_t i=0;i<n;++i)result[block*n+i][(block+1)*n+i]=c.integer(1);
    return result;
}

inline Matrix realPeriodicBlock(ScalarContext& c,const Matrix& input,bool circular) {
    const auto size=input.size();
    Matrix result(2*size,std::vector<Expr>(2*size,c.integer(0)));
    for(std::size_t i=0;i<size;++i)for(std::size_t j=0;j<size;++j) {
        c.tick();
        result[i][size+j]=input[i][j];
        result[size+i][j]=circular?c.neg(input[i][j]):input[i][j];
    }
    return result;
}

inline void absorbReport(Json& summary,Json report) {
    report.erase("entries");
    if(summary.is_null()) {
        summary=std::move(report);
        return;
    }
    if(report.at("outcome")!="evaluated")summary["outcome"]="refinement_not_resolved";
    for(const auto* key:{"squarings","taylor_terms"})
        summary[key]=std::max(summary.at(key).get<unsigned>(),report.at(key).get<unsigned>());
}

} // namespace mp_entire

// Each ordered block contains one ordering of the direction insertions.
// The sum over permutations gives the mixed derivative without assuming
// that the operators commute.
inline nlohmann::json entireMpMatrix(ScalarContext& c,const Matrix& input,unsigned digits,
                                     std::string_view name,const std::vector<Matrix>& directions={}) {
    using namespace mp_entire;
    const auto function=identify(name);
    const auto n=input.size();
    const auto blocks=static_cast<std::size_t>(function.order)+1+function.phiOrder;
    const bool periodic=function.circular||function.hyperbolic;
    const auto blockScale=(c.complex()||periodic)?2u:1u;
    const auto square=[n](const Matrix& matrix) {
        return matrix.size()==n&&std::ranges::all_of(matrix,[n](const auto& row){return row.size()==n;});
    };
    if(!n||n>8||blocks*n*blockScale>realBlockLimit||digits<2||digits>220||!square(input)||
       directions.size()!=function.order||!std::ranges::all_of(directions,square))
        throw Error(1,"Use a closed square matrix, matching Fréchet directions, 2..220 digits, and an equivalent real block order no larger than 16.");

    const bool odd=function.name=="sin"||function.name=="sinh";
    const auto offset=(blocks-1)*n;
    Json provenance=Json::array();
    for(const auto& condition:c.conditions())
        provenance.push_back({{"relation",condition.relation},{"expression",c.source(condition.expression)}});

    const auto evaluate=[&](unsigned precision) {
        Json report;
        std::vector<Expr> values(n*n,c.integer(0));
        const auto extract=[&](const Matrix& block,std::size_t position) {
            auto evaluated=c.complex()?complexExponentialBlock(c,block,precision):c.expMpMatrix(block,precision,true);
            std::vector<Expr> entries;
            for(std::size_t i=0;i<n;++i)for(std::size_t j=0;j<n;++j) {
                c.tick();
                entries.push_back(c.parse(evaluated.at("entries").at(i*block.size()+position+j).get_ref<const std::string&>()));
            }
            absorbReport(report,std::move(evaluated));
            return entries;
        };
        // Equivalent direction matrices share an index, so repeated direction
        // insertions contribute their multiplicity without repeated solves.
        std::vector<std::size_t> permutation(directions.size());
        std::iota(permutation.begin(),permutation.end(),std::size_t{0});
        unsigned multiplicity=1;
        for(std::size_t i=0;i<directions.size();++i) {
            std::size_t repetitions=1;
            for(std::size_t j=0;j<i;++j)if(directions[i]==directions[j]) {
                if(repetitions==1)permutation[i]=permutation[j];
                ++repetitions;
            }
            multiplicity*=static_cast<unsigned>(repetitions);
        }
        std::sort(permutation.begin(),permutation.end());
        do {
            auto jet=jetBlock(c,input,directions,permutation,function.phiOrder);
            std::vector<Expr> entries;
            if(periodic&&c.complex()) {
                // The two exponentials use the same triangular block and
                // preserve every direction in the scaled argument.
                if(function.circular) {
                    const auto imaginary=c.parse("I");
                    for(auto& row:jet)for(auto& entry:row)entry=c.mul(imaginary,entry);
                }
                auto positive=extract(jet,offset);
                for(auto& row:jet)for(auto& entry:row)entry=c.neg(entry);
                const auto negative=extract(jet,offset);
                const auto factor=c.parse(function.circular&&odd?"-I/2":"1/2");
                for(std::size_t i=0;i<positive.size();++i)
                    positive[i]=c.mul(factor,odd?c.sub(positive[i],negative[i]):c.add(positive[i],negative[i]));
                entries=std::move(positive);
            } else if(periodic) {
                entries=extract(realPeriodicBlock(c,jet,function.circular),offset+(odd?jet.size():0u));
            } else entries=extract(jet,offset);
            for(std::size_t i=0;i<values.size();++i)values[i]=c.add(values[i],entries[i]);
        } while(std::next_permutation(permutation.begin(),permutation.end()));
        if(multiplicity>1)
            for(auto& value:values)value=c.mul(c.integer(multiplicity),value);
        return std::pair{std::move(report),c.evaluatePoint(values,precision)};
    };

    const auto [coarse,initial]=evaluate(digits);
    auto [report,refined]=evaluate(digits+30);
    std::vector<Expr> differences,magnitudes;
    for(std::size_t i=0;i<initial.size();++i) {
        differences.push_back(c.function("abs",{c.sub(initial[i],refined[i])}));
        magnitudes.push_back(c.function("abs",{refined[i]}));
    }
    differences=c.evaluatePoint(differences,digits+30);
    magnitudes=c.evaluatePoint(magnitudes,digits+30);
    auto discrepancy=c.integer(0),scale=c.integer(1);
    for(std::size_t i=0;i<refined.size();++i) {
        c.tick();
        if(c.comparePrecisionScalars(differences[i],discrepancy)>0)discrepancy=differences[i];
        if(c.comparePrecisionScalars(magnitudes[i],scale)>0)scale=magnitudes[i];
    }
    const auto defect=c.evaluatePoint({c.div(discrepancy,scale)},digits+30).front();
    const bool verified=coarse.at("outcome")=="evaluated"&&report.at("outcome")=="evaluated"&&
        c.comparePrecisionScalars(defect,c.parse("1e-"+std::to_string(digits-1)))<=0;

    report["entries"]=Json::array();
    for(const auto& value:c.evaluatePoint(refined,digits))report["entries"].push_back(c.source(value));
    report["rows"]=report["columns"]=n;
    report["working_digits"]=digits;
    const bool exponential=function.name=="exp";
    if(c.complex())
        report["representation"]=exponential&&function.order<=1?
            (function.order?"mpc_complex_exponential_frechet":"mpc_complex_matrix_exponential"):
            (function.order?"mpc_entire_matrix_frechet_derivative":"mpc_entire_matrix_function");
    else
        report["representation"]=exponential&&function.order==2?"mpfr_matrix_exponential_second_frechet_derivative":
            function.order?(exponential&&function.order==1?"mpfr_matrix_exponential_frechet_derivative":
                            "mpfr_entire_matrix_frechet_derivative"):"mpfr_entire_matrix_function";
    report["function_name"]=name;
    report["derivative_order"]=function.order;
    report["method"]=c.complex()?"MPC coordinates and MPFR real block exponentials with extracted-output precision refinement":
        "MPFR block exponentials with independent extracted-output precision refinement";
    report["outcome"]=verified?"evaluated":"refinement_not_resolved";
    report["evidence"]=report["verification"]=verified?"numerical_refinement_checked":"unchecked";
    report["coverage"]=verified?"complete_for_declared_scope":"candidate_only";
    report["relative_refinement_defect"]=c.source(defect);
    report["refinement_bit_precision"]=report.at("bit_precision");
    report["bit_precision"]=coarse.at("bit_precision");
    report["provenance_conditions"]=std::move(provenance);
    report["text"]="Matrix "+std::string(name)+" evaluated with block exponentials and extracted-output precision refinement.";
    return report;
}

} // namespace penta::symbolic::core
