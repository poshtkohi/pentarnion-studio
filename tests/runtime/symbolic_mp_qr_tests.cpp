#include "symbolic_core.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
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

void identities(const Matrix& a,const Json& factor,double tolerance) {
    // Reparse the entries and recompute both identities at a separate precision.
    ScalarContext verifier;
    const auto rows=a.size(),columns=a.front().size(),economy=std::min(rows,columns);
    const auto& q=factor.at("entries");
    const auto& r=factor.at("r").at("entries");
    const auto& p=factor.at("permutation");
    check(factor.at("rows")==rows && factor.at("columns")==economy &&
          factor.at("r").at("rows")==economy && factor.at("r").at("columns")==columns,
          "wrong economy QR shapes");
    check(q.size()==rows*economy && r.size()==economy*columns && p.size()==columns,
          "wrong QR storage dimensions");
    auto sorted=p.get<std::vector<unsigned>>();
    std::sort(sorted.begin(),sorted.end());
    for(std::size_t j=0;j<columns;++j)check(sorted[j]==j+1,"QR permutation is not bijective");
    for(std::size_t i=0;i<economy;++i)for(std::size_t j=0;j<i;++j)
        check(number(verifier,point(verifier,r[i*columns+j]))==0,"R is not upper trapezoidal");
    for(std::size_t i=0;i<rows;++i)for(std::size_t j=0;j<columns;++j) {
        auto residual=verifier.neg(a[i][p[j].get<std::size_t>()-1]);
        for(std::size_t k=0;k<economy;++k)
            residual=verifier.add(residual,verifier.mul(point(verifier,q[i*economy+k]),point(verifier,r[k*columns+j])));
        check(std::abs(number(verifier,verifier.evaluatePoint({residual},135).front()))<tolerance,
              "independent QR reconstruction defect exceeded tolerance");
    }
    for(std::size_t i=0;i<economy;++i)for(std::size_t j=0;j<economy;++j) {
        auto defect=verifier.integer(i==j?-1:0);
        for(std::size_t k=0;k<rows;++k)
            defect=verifier.add(defect,verifier.mul(point(verifier,q[k*economy+i]),point(verifier,q[k*economy+j])));
        check(std::abs(number(verifier,verifier.evaluatePoint({defect},135).front()))<tolerance,
              "independent QR orthogonality defect exceeded tolerance");
    }
}

void factorsAndPrecision() {
    ScalarContext context;
    const auto tall=parsed(context,{{"1","3/2"},{"-1/3","2"},{"2/5","-7/2"}});
    const auto decomposition=context.factorMpQr(tall,80);
    check(decomposition["outcome"]=="factorized" && decomposition["estimated_numerical_rank"]==2 &&
          decomposition["permutation"]==Json{2,1},"tall matrix did not pivot the dominant column");
    check(decomposition["verification"]=="numerical_residual_checked" &&
          number(context,point(context,decomposition["relative_residual_inf"]))<1e-76 &&
          number(context,point(context,decomposition["orthogonality_defect_inf"]))<1e-76,
          "QR diagnostics did not resolve at the requested precision");
    identities(tall,decomposition,1e-76);

    const auto wide=parsed(context,{{"0","3","-1","3/2"},{"1","5","-3","1"}});
    identities(wide,context.factorMpQr(wide,80),1e-76);

    const auto zero=parsed(context,{{"0","0","0"},{"0","0","0"}});
    const auto none=context.factorMpQr(zero,60);
    check(none["estimated_numerical_rank"]==0 && none["outcome"]=="numerically_rank_deficient" &&
          none["verification"]=="numerical_residual_checked","zero matrix must yield valid rank-zero factors");
    identities(zero,none,1e-59);

    const auto dependent=parsed(context,{{"1","2"},{"2","4"},{"3","6"}});
    const auto one=context.factorMpQr(dependent,65);
    check(one["estimated_numerical_rank"]==1 && one["outcome"]=="numerically_rank_deficient",
          "dependent columns received a spurious numerical rank");
    identities(dependent,one,1e-62);

    const auto near=parsed(context,{{"1","1"},{"1","1+1e-45"},{"1","1-2e-45"}});
    const auto coarse=context.factorMpQr(near,30);
    const auto fine=context.factorMpQr(near,100);
    check(coarse["estimated_numerical_rank"]==1 && fine["estimated_numerical_rank"]==2 &&
          fine["outcome"]=="factorized","precision did not resolve the exact 1e-45 perturbation");
    check(number(context,point(context,fine["numerical_rank_threshold"]))<
          number(context,point(context,coarse["numerical_rank_threshold"])),
          "numerical rank threshold ignored the requested working precision");
    identities(near,fine,1e-96);

    const auto tiny=parsed(context,{{"1e-200","2e-200"},{"-3e-200","5e-200"}});
    const auto scaled=context.factorMpQr(tiny,80);
    check(scaled["estimated_numerical_rank"]==2 && scaled["outcome"]=="factorized" &&
          number(context,point(context,scaled["relative_residual_inf"]))<1e-76,
          "QR used an absolute tolerance on a small but well-scaled matrix");
}

void leastSquares() {
    ScalarContext context;
    const auto solve=[&](const Matrix& a,const Matrix& b,unsigned digits=80) {
        return context.solveMpLeastSquares(a,b,digits);
    };
    const auto a=parsed(context,{{"1","3"},{"1","0"},{"1","-3"}});
    const auto b=parsed(context,{{"6","-3"},{"0","9"},{"0","9"}});
    const auto report=solve(a,b);
    check(report["outcome"]=="least_squares_solved"&&report["verification"]=="numerical_stationarity_checked"&&
          report["estimated_numerical_rank"]==2&&report["rows"]==2&&report["columns"]==2&&
          report["permutation"]==Json({2,1}),"Overdetermined multiple RHS solve did not undo its pivoting.");
    const auto& values=report["entries"];
    const std::array<double,4> expected{2,5,1,-2};
    for(std::size_t i=0;i<expected.size();++i)
        check(std::abs(number(context,point(context,values[i]))-expected[i])<1e-14,
              "A least-squares minimizer has the wrong coefficient.");
    check(std::abs(number(context,point(context,report["fit_residual_inf"]))-4)<1e-14&&
          number(context,point(context,report["relative_stationarity_inf"]))<1e-74,
          "An inconsistent system must report a nonzero fit residual and a small stationarity residual.");

    const auto near=parsed(context,{{"1","1"},{"1","1+1e-45"},{"1","1-2e-45"}});
    const auto target=parsed(context,{{"3"},{"3+2e-45"},{"3-4e-45"}});
    const auto coarse=solve(near,target,32), fine=solve(near,target,110);
    check(coarse["outcome"]=="numerically_rank_deficient"&&coarse["estimated_numerical_rank"]==1&&
          !coarse.contains("entries")&&fine["outcome"]=="least_squares_solved"&&fine["estimated_numerical_rank"]==2,
          "Near-rank-deficient exact input vanished before working-precision evaluation.");
    const auto xError=context.sub(point(context,fine["entries"][0]),context.integer(1));
    const auto yError=context.sub(point(context,fine["entries"][1]),context.integer(2));
    check(std::abs(number(context,xError))<1e-59&&std::abs(number(context,yError))<1e-59,
          "Higher precision failed to resolve exact tiny perturbations.");

    const auto scaled=solve(parsed(context,{{"1e-200"},{"1e-200"},{"1e-200"}}),
                            parsed(context,{{"1e-200"},{"2e-200"},{"3e-200"}}));
    const auto zero=solve(a,parsed(context,{{"0"},{"0"},{"0"}}));
    check(scaled["outcome"]=="least_squares_solved"&&
          std::abs(number(context,point(context,scaled["entries"][0]))-2)<1e-14&&
          zero["outcome"]=="least_squares_solved"&&number(context,point(context,zero["relative_stationarity_inf"]))==0,
          "Least-squares termination depends on absolute scale or fails for zero RHS.");

    const auto refused=[&](const Matrix& coefficients,const Matrix& rhs) {
        try {(void)solve(coefficients,rhs);}
        catch(const Error& failure) {return failure.status==1;}
        return false;
    };
    check(refused(parsed(context,{{"1","2"}}),parsed(context,{{"3"}}))&&
          refused(a,parsed(context,{{"1"},{"2"}}))&&refused(a,parsed(context,{{"x"},{"2"},{"3"}})),
          "Wide systems, unmatched RHS heights or unresolved symbols were admitted.");
}

void validationAndCancellation() {
    bool cancel=false;
    ScalarContext context(false,[&](std::size_t){if(cancel)throw Error(6,"cancelled");});
    const auto scalar=parsed(context,{{"2"}});
    const auto ragged=parsed(context,{{"1","2"},{"3"}});
    const auto unresolved=parsed(context,{{"x"}});
    const auto refused=[&](const Matrix& matrix,unsigned digits,int expected) {
        try { (void)context.factorMpQr(matrix,digits); }
        catch(const Error& failure) { return failure.status==expected; }
        return false;
    };
    check(refused({},50,1) && refused(ragged,50,1) && refused(scalar,1,1) && refused(unresolved,50,1),
          "QR accepted an unsupported shape, precision or unresolved scalar");
    cancel=true;
    check(refused(scalar,50,6),"QR did not propagate cancellation");
}
}

int main() {
    try {
        factorsAndPrecision();
        validationAndCancellation();
        leastSquares();
        std::cout<<"MPFR column-pivoted QR and least-squares controls passed.\n";
        return 0;
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
