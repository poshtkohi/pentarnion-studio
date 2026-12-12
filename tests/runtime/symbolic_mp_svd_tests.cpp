#include "symbolic_core.hpp"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::symbolic::core;
using Json=nlohmann::json;

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

Matrix parsed(ScalarContext& context,std::initializer_list<std::initializer_list<const char*>> rows) {
    Matrix result;
    for(const auto& row:rows) {
        result.emplace_back();
        for(const auto* entry:row)result.back().push_back(context.parse(entry));
    }
    return result;
}

Expr point(ScalarContext& context,const Json& source) {
    return context.parse(source.get<std::string>());
}

double number(ScalarContext& context,const Expr& expression) {
    return context.numeric(expression).real();
}

std::vector<Expr> factor(ScalarContext& context,const Json& report,
                         std::size_t rows,std::size_t columns) {
    const auto& entries=report.at("entries");
    check(report.at("rows")==rows && report.at("columns")==columns &&
          entries.size()==rows*columns,"wrong economy SVD dimensions");
    std::vector<Expr> result;
    for(const auto& entry:entries)result.push_back(point(context,entry));
    return result;
}

void identities(const Matrix& a,const Json& report,double tolerance) {
    ScalarContext verifier;
    const auto rows=a.size(),columns=a.front().size(),count=std::min(rows,columns);
    const auto u=factor(verifier,report,rows,count);
    const auto s=factor(verifier,report.at("singular_values"),count,1);
    const auto v=factor(verifier,report.at("v"),columns,count);
    check(number(verifier,s.back())>=0,"negative singular value");
    for(std::size_t j=1;j<count;++j)
        check(number(verifier,s[j-1])>=number(verifier,s[j]),"singular values were not sorted");

    const auto verifiedAbsoluteValue=[&](const Expr& expression) {
        return std::abs(number(verifier,verifier.evaluatePoint({expression},135).front()));
    };
    for(std::size_t i=0;i<rows;++i)for(std::size_t j=0;j<columns;++j) {
        auto residual=verifier.neg(a[i][j]);
        for(std::size_t k=0;k<count;++k) {
            const auto term=verifier.mul(verifier.mul(u[i*count+k],s[k]),v[j*count+k]);
            residual=verifier.add(residual,term);
        }
        check(verifiedAbsoluteValue(residual)<tolerance,"independent SVD reconstruction failed");
    }

    for(const auto* side:{&u,&v}) {
        const auto sideRows=side->size()/count;
        for(std::size_t i=0;i<count;++i)for(std::size_t j=0;j<count;++j) {
            auto defect=verifier.integer(i==j?-1:0);
            for(std::size_t k=0;k<sideRows;++k)
                defect=verifier.add(defect,verifier.mul((*side)[k*count+i],(*side)[k*count+j]));
            check(verifiedAbsoluteValue(defect)<tolerance,"independent SVD orthogonality check failed");
        }
    }
}

void factorsAndPrecision() {
    ScalarContext context;
    const auto tall=parsed(context,{{"1","2"},{"2","1"},{"0","0"}});
    const auto decomposition=context.factorMpSvd(tall,80);
    check(decomposition["outcome"]=="factorized" && decomposition["estimated_numerical_rank"]==2 &&
          decomposition["verification"]=="numerical_residual_checked","known tall SVD failed");
    const auto values=factor(context,decomposition.at("singular_values"),2,1);
    check(number(context,values[0])==3 && number(context,values[1])==1,"known singular values differ");
    const auto rcond=point(context,decomposition.at("reciprocal_condition_estimate"));
    const auto ratioError=context.sub(rcond,context.parse("1/3"));
    check(std::abs(number(context,context.evaluatePoint({ratioError},135).front()))<1e-76,
          "reciprocal condition estimate differs from the known ratio 1/3");
    identities(tall,decomposition,1e-76);
    const auto wide=parsed(context,{{"1","2","0","-3"},{"2","1","0","1"}});
    identities(wide,context.factorMpSvd(wide,80),1e-76);

    const auto repeated=parsed(context,{{"0","2"},{"-2","0"},{"0","0"}});
    identities(repeated,context.factorMpSvd(repeated,80),1e-76);
    const auto zero=parsed(context,{{"0","0","0"},{"0","0","0"}});
    const auto none=context.factorMpSvd(zero,60);
    check(none["estimated_numerical_rank"]==0 && none["outcome"]=="numerically_rank_deficient" &&
          none["verification"]=="numerical_residual_checked","rank zero must have valid economy factors");
    check(number(context,point(context,none.at("reciprocal_condition_estimate")))==0,
          "zero matrix must report a zero reciprocal condition estimate");
    identities(zero,none,1e-59);
    const auto dependent=parsed(context,{{"1","2"},{"2","4"},{"3","6"}});
    const auto one=context.factorMpSvd(dependent,65);
    check(one["estimated_numerical_rank"]==1 && one["outcome"]=="numerically_rank_deficient",
          "dependent columns received spurious numerical rank");
    identities(dependent,one,1e-62);

    const auto near=parsed(context,{{"1","1"},{"1","1+1e-45"}});
    const auto coarse=context.factorMpSvd(near,30);
    const auto fine=context.factorMpSvd(near,100);
    check(coarse["estimated_numerical_rank"]==1 && fine["estimated_numerical_rank"]==2 &&
          fine["outcome"]=="factorized","precision did not resolve the exact 1e-45 perturbation");
    const auto fineCondition=number(context,point(context,fine.at("reciprocal_condition_estimate")));
    check(fineCondition>2.49e-46 && fineCondition<2.51e-46,
          "near rank deficiency was missed by the reciprocal condition estimate");
    const auto fineValues=factor(context,fine.at("singular_values"),2,1);
    auto determinantError=context.sub(context.mul(fineValues[0],fineValues[1]),context.parse("1e-45"));
    check(std::abs(number(context,context.evaluatePoint({determinantError},135).front()))<1e-96,
          "small singular value failed the independent determinant test");
    identities(near,fine,1e-96);

    const auto tiny=parsed(context,{{"1e-200","2e-200"},{"-3e-200","5e-200"}});
    const auto scaled=context.factorMpSvd(tiny,80);
    check(scaled["estimated_numerical_rank"]==2 && scaled["outcome"]=="factorized" &&
          number(context,point(context,scaled["relative_residual_inf"]))<1e-76 &&
          number(context,point(context,scaled["v_orthogonality_defect_inf"]))<1e-76,
          "SVD used an absolute tolerance on a small well-scaled matrix");

    Matrix hilbert(16);
    for(std::size_t i=0;i<hilbert.size();++i)for(std::size_t j=0;j<hilbert.size();++j) {
        hilbert[i].push_back(context.div(context.integer(1),context.integer(i+j+1)));
    }
    const auto illConditioned=context.factorMpSvd(hilbert,80);
    check(illConditioned["estimated_numerical_rank"]==16 && illConditioned["outcome"]=="factorized",
          "16-dimensional Hilbert SVD failed");
    check(number(context,point(context,illConditioned["u_orthogonality_defect_inf"]))<1e-76,
          "ill-conditioned SVD lost left orthogonality");
}

void validationAndCancellation() {
    bool cancel=false;
    ScalarContext context(false,[&](std::size_t){if(cancel)throw Error(6,"cancelled");});
    const auto scalar=parsed(context,{{"2"}});
    const auto ragged=parsed(context,{{"1","2"},{"3"}});
    const auto unresolved=parsed(context,{{"x"}});
    const auto refused=[&](const Matrix& matrix,unsigned digits,int expected) {
        try { (void)context.factorMpSvd(matrix,digits); }
        catch(const Error& failure) { return failure.status==expected; }
        return false;
    };
    check(refused(ragged,60,1),"ragged matrix was accepted");
    check(refused(unresolved,60,1),"open expression was accepted");
    check(refused(scalar,1001,1),"unbounded precision was accepted");
    check(refused(Matrix(17,std::vector<Expr>{context.integer(1)}),80,1),"ineligible matrix size was accepted");
    ScalarContext complex(true);
    bool rejectedComplex=false;
    try { (void)complex.factorMpSvd(parsed(complex,{{"I"}}),80); }
    catch(const Error& failure) { rejectedComplex=failure.status==1; }
    check(rejectedComplex,"complex matrix was accepted");
    identities(scalar,context.factorMpSvd(scalar,1000),1e-130);
    cancel=true;
    check(refused(scalar,60,6),"cancellation was ignored");
}
}

int main() {
    try {
        factorsAndPrecision();
        validationAndCancellation();
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
    return 0;
}
