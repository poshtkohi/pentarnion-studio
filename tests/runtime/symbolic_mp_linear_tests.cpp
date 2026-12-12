#include "symbolic_core.hpp"
#include <nlohmann/json.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::symbolic::core;
using Json=nlohmann::json;

void check(bool condition,const char* failure) {
    if(!condition)throw std::runtime_error(failure);
}

Matrix parsed(ScalarContext& context,std::initializer_list<std::initializer_list<const char*>> rows) {
    Matrix result;
    for(const auto& row:rows) {
        result.emplace_back();
        for(const auto* entry:row)result.back().push_back(context.parse(entry));
    }
    return result;
}

double discrepancy(ScalarContext& c,const Json& entry,const char* reference) {
    const auto defect=c.sub(c.parse(entry.get<std::string>()),c.parse(reference));
    return std::abs(c.numeric(c.evaluatePoint({defect},120).front()));
}

double diagnostic(ScalarContext& c,const Json& entry) {
    return c.numeric(c.parse(entry.get<std::string>())).real();
}

void checkSparseCg() {
    ScalarContext c;
    constexpr std::size_t n=24;
    std::vector<std::size_t> rows,columns;
    std::vector<Expr> coefficients,rhs(n,c.parse("1"));
    const auto add=[&](std::size_t row,std::size_t col,const char* value) {
        rows.push_back(row);
        columns.push_back(col);
        coefficients.push_back(c.parse(value));
    };
    for(std::size_t i=n;i>0;--i) {
        add(i,i,"2");
        if(i>1) {
            add(i,i-1,"-1");
            add(i-1,i,"-1");
        }
    }
    const auto absolute=c.parse("0"),relative=c.parse("1e-65");
    const auto reference=c.solveMpSparseCg(rows,columns,coefficients,rhs,absolute,relative,85,64,true);
    check(reference["converged"]==1&&reference["rows"]==n&&reference["nonzeros"]==3*n-2&&
          reference["preconditioner"]=="jacobi"&&diagnostic(c,reference["relative_residual_inf"])<1e-65,
          "MPFR Jacobi CG lost a sparse Poisson solution or its independent residual check.");
    for(std::size_t i=1;i<=n;++i) {
        const auto expected=std::to_string(i*(n+1-i)/2);
        check(discrepancy(c,reference["entries"][i-1],expected.c_str())<1e-63,
              "Sparse CG missed the exact finite-difference profile.");
    }
    const auto limited=c.solveMpSparseCg(rows,columns,coefficients,rhs,absolute,relative,85,1,false);
    check(limited["converged"]==0&&limited["outcome"]=="iteration_limit"&&limited["iterations"]==1&&
          limited["execution"]=="partial"&&diagnostic(c,limited["relative_residual_inf"])>1e-65,
          "An iteration-limited result incorrectly reported convergence.");

    const std::vector<Expr> near{c.parse("1+1e-45"),c.parse("1"),c.parse("1"),c.parse("1+1e-45")};
    const std::vector<Expr> contrast{c.parse("1e-45"),c.parse("-1e-45")};
    const std::vector<std::size_t> i{1,1,2,2},j{1,2,1,2};
    const auto resolved=c.solveMpSparseCg(i,j,near,contrast,absolute,c.parse("1e-35"),100,10,true);
    check(resolved["converged"]==1&&discrepancy(c,resolved["entries"][0],"1")<1e-45&&
          discrepancy(c,resolved["entries"][1],"-1")<1e-45,
          "Sparse SPD resolution collapsed a 45-digit contrast.");
    const auto refuses=[&](const auto& operation,const char* message) {
        try {operation();}
        catch(const Error& error) {check(error.status==1,message);return;}
        throw std::runtime_error(message);
    };
    refuses([&]{c.solveMpSparseCg(i,j,near,contrast,absolute,relative,25,10,true);},
            "A matrix degenerate at working precision passed the SPD scope check.");
    auto asymmetric=near;
    asymmetric[2]=c.parse("-1");
    refuses([&]{c.solveMpSparseCg(i,j,asymmetric,contrast,absolute,relative,100,10,true);},
            "An asymmetric sparse matrix passed the SPD scope check.");
    refuses([&]{c.solveMpSparseCg({1,1,2,2},{1,1,1,2},near,contrast,absolute,relative,100,10,true);},
            "Duplicate sparse coordinates passed validation.");

    const auto jacobi=c.solveMpSparseCg({1,2,3},{1,2,3},{c.parse("1"),c.parse("10^40"),c.parse("1/4")},
        {c.parse("1"),c.parse("2*10^40"),c.parse("3/4")},absolute,relative,100,1,true);
    check(jacobi["converged"]==1&&jacobi["iterations"]==1&&diagnostic(c,jacobi["input_residual_inf"])==0,
          "Jacobi preconditioning did not solve a scaled diagonal system in one step.");
}

void checkMpGmres() {
    ScalarContext c;
    const auto atol=c.parse("0"),rtol=c.parse("1e-70");
    const std::vector<Expr> rhs{c.parse("8"),c.parse("5"),c.parse("17")};
    const std::vector<std::size_t> rows{1,1,2,2,3,3},cols{1,2,2,3,1,3};
    const std::vector<Expr> values{c.parse("4"),c.parse("2"),c.parse("4"),c.parse("-1"),
        c.parse("2"),c.parse("5")};
    const auto sparse=c.solveMpGmres(rows,cols,values,{},rhs,atol,rtol,100,20,3,true);
    check(sparse["converged"]==1&&sparse["operator_kind"]=="sparse_coordinates"&&
          diagnostic(c,sparse["relative_residual_inf"])<1e-70&&
          discrepancy(c,sparse["entries"][0],"1")<1e-70&&
          discrepancy(c,sparse["entries"][1],"2")<1e-70&&
          discrepancy(c,sparse["entries"][2],"3")<1e-70,
        "Nonsymmetric Jacobi-GMRES did not recover the known solution and independent residual.");
    const auto restarted=c.solveMpGmres(rows,cols,values,{},rhs,atol,c.parse("1e-20"),100,250,2,false);
    check(restarted["converged"]==1&&restarted["restarts"].get<unsigned>()>0,
        "The shortened Arnoldi basis did not exercise rescans of the true residual.");
    const auto limited=c.solveMpGmres(rows,cols,values,{},rhs,atol,rtol,100,1,3,false);
    check(limited["converged"]==0&&limited["execution"]=="partial"&&limited["iterations"]==1,
        "An iteration limit was reported as convergence.");

    const std::vector<std::string> coordinates{"x","y"};
    const auto op=[&](const char* first,const char* second) {
        return std::vector<Expr>{c.parse(first),c.parse(second)};
    };
    const auto tiny=op("x+y","x+(1+1e-45)*y");
    const std::vector<Expr> contrast{c.parse("0"),c.parse("-1e-45")};
    const auto matrixFree=c.solveMpGmres({}, {},tiny,coordinates,contrast,atol,c.parse("1e-30"),
                                            130,10,2,false);
    check(matrixFree["converged"]==1&&matrixFree["operator_kind"]=="matrix_free_symbolic_tape"&&
          discrepancy(c,matrixFree["entries"][0],"1")<1e-45&&
          discrepancy(c,matrixFree["entries"][1],"-1")<1e-45,
        "Matrix-free Krylov callback lost a contrast below binary64.");
    const auto stabilized=c.solveMpGmres({1,1,2,2},{1,2,1,2},
        {c.parse("4"),c.parse("2"),c.parse("1"),c.parse("-1")},{},op("8","-1"),
        atol,rtol,100,20,8,true,true);
    check(stabilized["converged"]==1&&stabilized["method"]=="MPFR BiCGSTAB"&&
          discrepancy(c,stabilized["entries"][0],"1")<1e-75&&discrepancy(c,stabilized["entries"][1],"2")<1e-75,
          "Sparse BiCGSTAB failed a nonsymmetric manufactured solution.");
    const auto scaled=c.solveMpGmres({},{},op("1e-40*x","1e40*y"),coordinates,
        op("1e-40","2e40"),atol,rtol,100,8,2,true);
    check(scaled["converged"]==1&&scaled["iterations"]==1&&
          discrepancy(c,scaled["entries"][0],"1")<1e-70&&discrepancy(c,scaled["entries"][1],"2")<1e-70,
          "Precision-native matrix-free Jacobi failed to remove diagonal scaling.");
    const auto permutation=c.solveMpGmres({1,2},{2,1},op("1","1"),{},op("2","1"),
                                          atol,rtol,100,4,2,false);
    check(permutation["converged"]==1&&discrepancy(c,permutation["entries"][0],"1")<1e-75,
        "An unpreconditioned nonsingular sparse operator was wrongly required to have a diagonal.");
    const auto singular=c.solveMpGmres({1},{1},{c.parse("1")},{},op("0","1"),atol,rtol,100,4,2,false);
    check(singular["converged"]==0&&singular["outcome"]=="arnoldi_breakdown",
        "A breakdown with a nonzero guard residual was reported as convergence.");
    for(const auto& invalid:{op("x*y","x"),op("x+1","y"),op("x/q","y")}) {
        bool refused=false;
        try {
            (void)c.solveMpGmres({}, {},invalid,coordinates,contrast,atol,rtol,100,3,2,false);
        } catch(const Error& failure) { refused=failure.status==1; }
        check(refused,"Matrix-free GMRES accepted a nonlinear, inhomogeneous, or unresolved action.");
    }
}

void checkMpLu() {
    ScalarContext c;
    const auto input=parsed(c,{{"0","2","1"},{"1","0","3"},{"9","3","20"}});
    const auto factors=c.factorMpLu(input,85);
    check(factors["factors_valid"]==1&&factors["outcome"]=="factorized"&&
          factors["estimated_numerical_rank"]==3&&factors["row_permutation"][0]==3&&
          factors["column_permutation"][0]==3&&factors["rounding"]=="nearest_even",
          "Complete-pivot MPFR LU lost rank, rounding or both leading permutations.");
    check(diagnostic(c,factors["input_residual_inf"])<1e-80&&
          diagnostic(c,factors["working_residual_inf"])<1e-80,
          "LU reconstruction missed its guard-precision error target.");
    for(std::size_t i=0;i<3;++i)for(std::size_t j=0;j<3;++j) {
        auto product=c.integer(0);
        for(std::size_t k=0;k<3;++k) {
            const auto l=c.parse(factors["entries"][i*3+k].get<std::string>());
            const auto u=c.parse(factors["u"]["entries"][k*3+j].get<std::string>());
            product=c.add(product,c.mul(l,u));
        }
        const auto row=factors["row_permutation"][i].get<std::size_t>()-1;
        const auto col=factors["column_permutation"][j].get<std::size_t>()-1;
        check(std::abs(c.numeric(c.evaluatePoint({c.sub(product,input[row][col])},110).front()).real())<1e-80,
              "The factors reconstruct a different ordering than the returned permutations.");
    }

    const auto rankOne=c.factorMpLu(parsed(c,{{"1","2"},{"2","4"}}),80);
    check(rankOne["outcome"]=="singular_at_working_precision"&&rankOne["factors_valid"]==1&&
          rankOne["estimated_numerical_rank"]==1&&rankOne["nonzero_elimination_pivots"]==1&&
          diagnostic(c,rankOne["input_residual_inf"])==0,
          "An exact singular LU lost its usable reconstruction.");
    const auto zero=c.factorMpLu(parsed(c,{{"0","0"},{"0","0"}}),40);
    check(zero["factors_valid"]==1&&zero["nonzero_elimination_pivots"]==0&&
          diagnostic(c,zero["relative_residual_inf"])==0&&diagnostic(c,zero["entries"][0])==1,
          "The zero matrix must return identity lower factor and zero relative residual.");
    const auto near=parsed(c,{{"1","1"},{"1","1+1e-42"}});
    const auto coarse=c.factorMpLu(near,30),refined=c.factorMpLu(near,85);
    check(coarse["estimated_numerical_rank"]==1&&coarse["factors_valid"]==1&&
          diagnostic(c,coarse["working_residual_inf"])==0&&diagnostic(c,coarse["input_residual_inf"])>0&&
          refined["estimated_numerical_rank"]==2&&refined["factors_valid"]==1,
          "LU confused rounding-induced singularity with a failed reconstruction or ignored refined precision.");
}

void checkSystems() {
    ScalarContext c;
    const auto solved=c.solveMpLinear(parsed(c,{{"2","1"},{"1","3"}}),
        parsed(c,{{"1/3","2"},{"-1","1/7"}}),80);
    check(solved["outcome"]=="solved"&&solved["condition_estimate_reliable"]==true,
        "well-conditioned exact input was not solved");
    check(solved["rows"]==2&&solved["columns"]==2,"multi-RHS solution shape was lost");
    const char* reference[]={"2/5","41/35","-7/15","-12/35"};
    for(std::size_t i=0;i<4;++i)
        check(discrepancy(c,solved["entries"][i],reference[i])<1e-77,
            "complete pivoting failed the analytical multi-RHS test");
    check(discrepancy(c,solved["condition_estimate_inf"],"16/5")<1e-77,
        "condition estimate was not the known infinity-norm condition number");
    check(discrepancy(c,solved["reciprocal_condition_estimate_inf"],"5/16")<1e-77,
        "reciprocal condition estimate was inaccurate");
    check(diagnostic(c,solved["input_residual_inf"])<1e-77 &&
          diagnostic(c,solved["estimated_relative_backward_error"])<1e-77,
        "well-conditioned solve missed its precision-scale residual");

    const auto near=parsed(c,{{"1","1"},{"1","1+1e-45"}});
    const auto nearRhs=parsed(c,{{"3"},{"3+2e-45"}});
    const auto collapsed=c.solveMpLinear(near,nearRhs,30);
    check(collapsed["outcome"]=="singular_at_working_precision"&&collapsed["estimated_numerical_rank"]==1&&
          collapsed["entries"].empty()&&!collapsed.contains("condition_estimate_inf")&&
          !collapsed.contains("exact_rank"),
        "double-indistinguishable input was given a spurious rank or condition estimate");
    const auto marginal=c.solveMpLinear(near,nearRhs,46);
    check(marginal["outcome"]=="ill_conditioned_at_working_precision"&&marginal["condition_estimate_reliable"]==false&&
          marginal["evidence"]=="unchecked","near-singularity was concealed by the small residual");
    const auto recovered=c.solveMpLinear(near,nearRhs,100);
    check(recovered["outcome"]=="solved"&&recovered["estimated_numerical_rank"]==2,
        "higher working precision did not resolve the near-singular pivot");
    check(discrepancy(c,recovered["entries"][0],"1")<2e-54&&
          discrepancy(c,recovered["entries"][1],"2")<2e-54,
        "near-singular system lost exact input digits before solving");
    check(std::abs(diagnostic(c,recovered["condition_estimate_inf"])/4e45-1)<1e-14&&
          diagnostic(c,recovered["input_residual_inf"])<2e-98,
        "near-singular system did not report the independent large condition and small residual");

    const auto rankOne=c.solveMpLinear(parsed(c,{{"0","1"},{"0","0"}}),parsed(c,{{"5"},{"0"}}),60);
    check(rankOne["estimated_numerical_rank"]==1&&rankOne["nonzero_elimination_pivots"]==1,
        "zero leading column concealed a nonzero numerical rank");
    const auto imported=parsed(c,{{"2"}});
    const auto rounded=c.evaluatePoint({c.parse("1/7")},30).at(0);
    const auto reused=c.solveMpLinear(imported,{{rounded}},100);
    const auto actual=c.div(rounded,c.parse("2"));
    check(discrepancy(c,reused["entries"][0],c.source(actual).c_str())<1e-98,
        "solver could not reuse a rounded MPFR input as stored");
}

#ifdef PENTA_HAVE_MPC
void checkComplexGmres() {
    ScalarContext complex(true);
    const auto zero=complex.parse("0"),tiny=complex.parse("1e-65");
    const auto sparse=complex.solveMpGmres({1,1,2,2},{1,2,1,2},
        {complex.parse("1+I"),complex.parse("2-I"),complex.parse("I"),complex.parse("3+2*I")},
        {},{complex.parse("7"),complex.parse("5+8*I")},zero,tiny,95,12,4,true);
    check(sparse.at("representation")=="mpc_paired_krylov_solution"&&sparse["rows"]==2&&
          sparse["diagnostic_norm"]=="complex_modulus_infinity_norm"&&sparse["converged"]==1&&
          sparse["preconditioner"]=="jacobi"&&discrepancy(complex,sparse["entries"][0],"1-I")<1e-64&&
          discrepancy(complex,sparse["entries"][1],"2+I")<1e-64&&
          diagnostic(complex,sparse["input_residual_inf"])<1e-64,
          "Complex sparse GMRES lost a coordinate, Jacobi diagonal, or independently recomputed residual.");

    const auto diagonal=complex.solveMpGmres({1},{1},{complex.parse("I")},{},
        {complex.parse("1")},zero,tiny,95,1,1,true);
    check(diagonal["converged"]==1&&discrepancy(complex,diagonal["entries"][0],"-I")<1e-64,
          "Complex Jacobi rejected the nonzero imaginary diagonal or changed its inverse.");
    const auto truncated=complex.solveMpGmres({1},{1},{complex.parse("I")},{},
        {complex.parse("1")},zero,tiny,95,1,1,false);
    check(truncated["converged"]==0&&truncated["outcome"]=="iteration_limit"&&
          diagnostic(complex,truncated["input_residual_inf"])==1,
          "The guard-precision check certified a stalled one-step real Arnoldi iteration.");

    const auto magnitude=complex.solveMpGmres({1},{1},{zero},{},{complex.parse("4/5+4*I/5")},
        complex.parse("1"),zero,95,2,2,false);
    check(magnitude["converged"]==0&&diagnostic(complex,magnitude["input_residual_inf"])>1,
          "The residual test measured one real coordinate instead of complex modulus.");

    const std::vector<std::string> coordinates{"z","w"};
    const std::vector<Expr> action{complex.parse("conj(z)+I*w"),complex.parse("z+(2-I)*w")};
    const std::vector<Expr> rhs{complex.parse("2+I"),complex.parse("4-3*I")};
    const auto matrixFree=complex.solveMpGmres({},{},action,coordinates,rhs,zero,tiny,95,12,4,false);
    const auto block=complex.solveMpGmres({},{},action,coordinates,rhs,zero,tiny,95,12,4,true);
    check(block["converged"]==1&&block["preconditioner"]=="jacobi"&&
          discrepancy(complex,block["entries"][0],"1+I")<1e-72,
          "Complex matrix-free Jacobi must invert the real-linear conjugation block.");
    check(matrixFree["converged"]==1&&matrixFree["coverage"]=="checked_real_linear_complex_action"&&
          discrepancy(complex,matrixFree["entries"][0],"1+I")<1e-64&&
          discrepancy(complex,matrixFree["entries"][1],"2-I")<1e-64,
          "Matrix-free complex GMRES did not preserve the conjugating linear action.");
    bool nonlinear=false,nonrealTolerance=false;
    try {
        (void)complex.solveMpGmres({},{},{complex.parse("z*conj(z)"),action[1]},coordinates,rhs,
            zero,tiny,95,10,4,false);
    } catch(const Error& e) { nonlinear=e.status==1; }
    try {
        (void)complex.solveMpGmres({},{},action,coordinates,rhs,complex.parse("I"),tiny,95,10,4,false);
    } catch(const Error& e) { nonrealTolerance=e.status==1; }
    check(nonlinear&&nonrealTolerance,"Complex GMRES accepted a nonlinear action or complex tolerance.");
}

void checkComplexSystems() {
    bool cancelled=false;
    ScalarContext c(true,[&](std::size_t){if(cancelled)throw Error(6,"cancelled by caller");});
    const auto a=parsed(c,{{"1+I","2"},{"0","1-I"}});
    const auto b=parsed(c,{{"1+I+4e-90*I","2+I"},{"2e-90+2e-90*I","1-I"}});
    const auto solved=c.solveMpComplexLinear(a,b,160);
    check(solved["outcome"]=="solved"&&solved["estimated_numerical_rank"]==2&&
        solved["rows"]==2&&solved["columns"]==2,"complex solve lost the multi-RHS shape or full rank");
    const char* expected[]={"1","(1+I)/2","2e-90*I","1"};
    for(std::size_t index=0;index<4;++index) {
        const auto point=c.parse(solved["entries"][index].get<std::string>());
        check(c.equal(point,c.evaluatePoint({point},160).front()),"complex solution is not a canonical stored point");
        const auto difference=c.sub(point,c.parse(expected[index]));
        check(std::abs(c.numeric(c.evaluatePoint({difference},180).front()))<1e-145,
            "real block solve did not recover the analytical complex solution");
    }
    const auto singular=c.solveMpComplexLinear(parsed(c,{{"I","2*I"},{"1","2"}}),b,160);
    check(singular["outcome"]=="singular_at_working_precision"&&singular["estimated_numerical_rank"]==1&&
        singular["entries"].empty(),"singular complex system returned a spurious solution");
    const auto tall=parsed(c,{{"1+I"},{"2-I"},{"I"}});
    const auto observations=parsed(c,{{"5+2*I","3+7*I"},{"2-3*I","5-I"},{"1+2*I","-1+3*I"}});
    const auto fit=c.solveMpLeastSquares(tall,observations,110);
    check(fit["outcome"]=="least_squares_solved"&&fit["estimated_numerical_rank"]==1&&
        fit["embedded_real_numerical_rank"]==2&&fit["rows"]==1&&fit["columns"]==2,
        "Complex least squares lost the real-block rank or multiple RHS shape");
    check(discrepancy(c,fit["entries"][0],"2-I")<1e-100&&
          discrepancy(c,fit["entries"][1],"3+I")<1e-100&&
          discrepancy(c,fit["fit_residual_inf"],"3")<1e-100,
        "Complex least squares failed the orthogonal residual benchmark");
    const auto dependent=parsed(c,{{"1+I","I*(1+I)"},{"2-I","I*(2-I)"},{"I","-1"}});
    const auto unresolved=c.solveMpLeastSquares(dependent,observations,110);
    check(unresolved["outcome"]=="numerically_rank_deficient"&&unresolved["estimated_numerical_rank"]==1&&
          !unresolved.contains("entries"),"Rank-deficient complex least squares returned a candidate");

    cancelled=true;
    bool refused=false;
    try { (void)c.solveMpComplexLinear(a,b,160); }
    catch(const Error& failure) { refused=failure.status==6; }
    check(refused,"complex solve swallowed cancellation");
}
#endif

void validateAndCancel() {
    bool cancelled=false;
    ScalarContext c(false,[&](std::size_t){if(cancelled)throw Error(6,"cancelled by caller");});
    const auto a=parsed(c,{{"2"}});
    const auto b=parsed(c,{{"1"}});
    const auto invalid=parsed(c,{{"x"}});
    bool refused=false;
    try { (void)c.solveMpLinear(a,invalid,50); }
    catch(const Error& failure) { refused=failure.status==1; }
    check(refused,"linear solve silently accepted an unresolved symbol");
    refused=false;
    try { (void)c.solveMpLinear(parsed(c,{{"1","2"}}),b,50); }
    catch(const Error& failure) { refused=failure.status==1; }
    check(refused,"linear solve silently reshaped a nonsquare matrix");
    cancelled=true;
    refused=false;
    try { (void)c.solveMpLinear(a,b,50); }
    catch(const Error& failure) { refused=failure.status==6; }
    check(refused,"linear solve swallowed cancellation");
}

} // namespace

int main() {
    try {
        checkSparseCg();
        checkMpGmres();
        checkMpLu();
        checkSystems();
#ifdef PENTA_HAVE_MPC
        checkComplexSystems();
        checkComplexGmres();
#endif
        validateAndCancel();
        std::cout<<"MPFR linear solve controls passed.\n";
        return 0;
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
