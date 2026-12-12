// MPFR restarted GMRES for real and paired real/imaginary operators.
#ifdef PENTA_HAVE_MPFR
namespace {

using MpMatrixAction=std::function<void(const MpOdeVector&,MpOdeVector&)>;

class MpGmresKrylov {
public:
    MpGmresKrylov(ScalarContext& context,unsigned bits,std::size_t n,std::size_t restart,
                  const MpMatrixAction& action)
        : context_(context),bits_(bits),n_(n),restart_(restart),action_(action),
          h_(mpOdeVector((restart+1)*restart,bits)),cosines_(mpOdeVector(restart,bits)),
          sines_(mpOdeVector(restart,bits)),g_(mpOdeVector(restart+1,bits)),
          coefficients_(mpOdeVector(restart,bits)),work_(mpOdeVector(n,bits)),
          norm_(bits),dot_(bits),temporary_(bits) {
        for(std::size_t i=0;i<=restart;++i)basis_.push_back(mpOdeVector(n,bits));
    }

    bool advance(MpOdeVector& solution,const MpOdeVector& residual,std::size_t maximum,
                 std::size_t& iterations,mpfr_srcptr residualTarget,bool earlyStop) {
        for(auto& entry:h_)mpfr_set_zero(entry.value,1);
        for(auto& entry:g_)mpfr_set_zero(entry.value,1);
        norm(g_[0].value,residual);
        if(mpfr_zero_p(g_[0].value))return false;
        normalize(basis_[0],residual,g_[0].value);

        std::size_t usable=0;
        bool breakdown=false;
        while(usable<restart_&&iterations<maximum) {
            const auto j=usable;
            context_.tick((n_*(3+4*j)+2*restart_)*(1+bits_/128));
            action_(basis_[j],work_);
            ++iterations;
            // Two modified Gram-Schmidt passes reduce loss of orthogonality.
            for(unsigned pass=0;pass<2;++pass) {
                for(std::size_t i=0;i<=j;++i) {
                    cgDot(dot_.value,basis_[i],work_);
                    mpfr_add(h(i,j),h(i,j),dot_.value,rounding);
                    mpfr_neg(dot_.value,dot_.value,rounding);
                    for(std::size_t axis=0;axis<n_;++axis)
                        mpfr_fma(work_[axis].value,dot_.value,basis_[i][axis].value,work_[axis].value,rounding);
                }
            }
            norm(h(j+1,j),work_);
            const bool hasNext=!mpfr_zero_p(h(j+1,j));
            if(hasNext)normalize(basis_[j+1],work_,h(j+1,j));
            for(std::size_t i=0;i<j;++i)rotate(h(i,j),h(i+1,j),i);
            mpfr_hypot(norm_.value,h(j,j),h(j+1,j),rounding);
            validatePoint(norm_.value);
            if(mpfr_zero_p(norm_.value)) {
                breakdown=true;
                break;
            }
            mpfr_div(cosines_[j].value,h(j,j),norm_.value,rounding);
            mpfr_div(sines_[j].value,h(j+1,j),norm_.value,rounding);
            mpfr_set(h(j,j),norm_.value,rounding);
            mpfr_set_zero(h(j+1,j),1);
            rotate(g_[j].value,g_[j+1].value,j);
            ++usable;
            if(!hasNext) {
                breakdown=true;
                break;
            }
            if(earlyStop&&mpfr_cmpabs(g_[j+1].value,residualTarget)<=0)break;
        }
        for(std::size_t i=usable;i>0;--i) {
            const auto row=i-1;
            auto entry=coefficients_[row].value;
            mpfr_set(entry,g_[row].value,rounding);
            for(std::size_t j=i;j<usable;++j) {
                mpfr_neg(dot_.value,h(row,j),rounding);
                mpfr_fma(entry,dot_.value,coefficients_[j].value,entry,rounding);
            }
            mpfr_div(entry,entry,h(row,row),rounding);
            validatePoint(entry);
        }
        context_.tick(n_*usable*(1+bits_/128));
        for(std::size_t i=0;i<usable;++i)
            for(std::size_t axis=0;axis<n_;++axis)
                mpfr_fma(solution[axis].value,coefficients_[i].value,basis_[i][axis].value,solution[axis].value,rounding);
        return usable>0&&!breakdown;
    }

private:
    static void norm(mpfr_ptr result,const MpOdeVector& vector) {
        cgDot(result,vector,vector);
        mpfr_sqrt(result,result,rounding);
        validatePoint(result);
    }

    static void normalize(MpOdeVector& output,const MpOdeVector& input,mpfr_srcptr length) {
        for(std::size_t i=0;i<output.size();++i)
            mpfr_div(output[i].value,input[i].value,length,rounding);
    }

    mpfr_ptr h(std::size_t row,std::size_t column) {return h_[column*(restart_+1)+row].value;}

    void rotate(mpfr_ptr first,mpfr_ptr second,std::size_t index) {
        const auto c=cosines_[index].value,s=sines_[index].value;
        mpfr_mul(temporary_.value,c,first,rounding);
        mpfr_fma(temporary_.value,s,second,temporary_.value,rounding);
        mpfr_mul(second,c,second,rounding);
        mpfr_neg(dot_.value,s,rounding);
        mpfr_fma(second,dot_.value,first,second,rounding);
        mpfr_set(first,temporary_.value,rounding);
    }

    ScalarContext& context_;
    unsigned bits_;
    std::size_t n_,restart_;
    const MpMatrixAction& action_;
    std::vector<MpOdeVector> basis_;
    MpOdeVector h_,cosines_,sines_,g_,coefficients_,work_;
    MpFloat norm_,dot_,temporary_;
};

class MpBiCgStabCycle {
public:
    MpBiCgStabCycle(ScalarContext& context,unsigned bits,std::size_t order,std::size_t refresh,
                    const MpMatrixAction& action)
        : context_(context),bits_(bits),refresh_(refresh),action_(action),
          residual_(mpOdeVector(order,bits)),direction_(mpOdeVector(order,bits)),
          image_(mpOdeVector(order,bits)),intermediate_(mpOdeVector(order,bits)),
          secondImage_(mpOdeVector(order,bits)),rho_(bits),previous_(bits),alpha_(bits),
          omega_(bits),beta_(bits),divisor_(bits),temporary_(bits) {}

    bool advance(MpOdeVector& solution,const MpOdeVector& shadow,std::size_t maximum,
                 std::size_t& iterations) {
        copyMpOdeVector(residual_,shadow);
        for(std::size_t step=0;step<refresh_&&iterations<maximum;++step) {
            const auto order=solution.size();
            context_.tick(order*(20+bits_/16));
            cgDot(rho_.value,shadow,residual_);
            if(mpfr_zero_p(rho_.value))return false;
            if(step==0)copyMpOdeVector(direction_,residual_);
            else {
                mpfr_div(beta_.value,rho_.value,previous_.value,rounding);
                mpfr_div(temporary_.value,alpha_.value,omega_.value,rounding);
                mpfr_mul(beta_.value,beta_.value,temporary_.value,rounding);
                validatePoint(beta_.value);
                mpfr_neg(temporary_.value,omega_.value,rounding);
                for(std::size_t i=0;i<order;++i) {
                    auto target=direction_[i].value;
                    mpfr_fma(target,temporary_.value,image_[i].value,target,rounding);
                    mpfr_fma(target,beta_.value,target,residual_[i].value,rounding);
                    validatePoint(target);
                }
            }
            action_(direction_,image_);
            ++iterations;
            cgDot(divisor_.value,shadow,image_);
            if(mpfr_zero_p(divisor_.value))return false;
            mpfr_div(alpha_.value,rho_.value,divisor_.value,rounding);
            validatePoint(alpha_.value);
            mpfr_neg(temporary_.value,alpha_.value,rounding);
            bool zero=true;
            for(std::size_t i=0;i<order;++i) {
                mpfr_fma(intermediate_[i].value,temporary_.value,image_[i].value,residual_[i].value,rounding);
                validatePoint(intermediate_[i].value);
                zero=zero&&mpfr_zero_p(intermediate_[i].value);
                mpfr_fma(solution[i].value,alpha_.value,direction_[i].value,solution[i].value,rounding);
                validatePoint(solution[i].value);
            }
            if(zero)return true;
            action_(intermediate_,secondImage_);
            cgDot(divisor_.value,secondImage_,secondImage_);
            if(mpfr_zero_p(divisor_.value))return false;
            cgDot(omega_.value,secondImage_,intermediate_);
            if(mpfr_zero_p(omega_.value))return false;
            mpfr_div(omega_.value,omega_.value,divisor_.value,rounding);
            validatePoint(omega_.value);
            if(mpfr_zero_p(omega_.value))return false;
            mpfr_neg(temporary_.value,omega_.value,rounding);
            for(std::size_t i=0;i<order;++i) {
                mpfr_fma(solution[i].value,omega_.value,intermediate_[i].value,solution[i].value,rounding);
                mpfr_fma(residual_[i].value,temporary_.value,secondImage_[i].value,intermediate_[i].value,rounding);
                validatePoint(solution[i].value);
                validatePoint(residual_[i].value);
            }
            mpfr_set(previous_.value,rho_.value,rounding);
        }
        return true;
    }

private:
    ScalarContext& context_;
    unsigned bits_;
    std::size_t refresh_;
    const MpMatrixAction& action_;
    MpOdeVector residual_,direction_,image_,intermediate_,secondImage_;
    MpFloat rho_,previous_,alpha_,omega_,beta_,divisor_,temporary_;
};

void validateLinearAction(ScalarContext& context,const std::vector<Expr>& outputs,
                          const std::map<std::string,std::size_t>& inputs) {
    Substitutions zero;
    for(const auto& [name,index]:inputs) {
        (void)index;
        zero.emplace(name,context.integer(0));
    }
    for(const auto& expression:outputs) {
        for(const auto& name:context.symbols(expression)) {
            if(!inputs.contains(name))
                throw Error(1,"A matrix-free GMRES action can use only its declared vector coordinates and closed scalars.");
            if(!context.symbols(context.diff(expression,name)).empty())
                throw Error(1,"A matrix-free GMRES action must be linear in its vector coordinates.");
        }
        const auto origin=context.substitute(expression,zero);
        if(!context.isZero(origin)&&context.zero(origin)!="proved")
            throw Error(1,"A matrix-free GMRES action must map zero to zero.");
    }
    for(const auto& condition:context.conditions())
        if(!context.symbols(condition.expression).empty())
            throw Error(1,"A matrix-free GMRES action cannot carry a coordinate-dependent domain guard.");
}

} // namespace
#endif

nlohmann::json ScalarContext::solveMpGmres(const std::vector<std::size_t>& rows,
    const std::vector<std::size_t>& columns,const std::vector<Expr>& coefficients,
    const std::vector<std::string>& coordinates,const std::vector<Expr>& rhs,
    const Expr& absoluteTolerance,const Expr& relativeTolerance,unsigned digits,
    std::size_t maximumIterations,std::size_t restart,bool jacobi,bool stabilized) {
    if(!complex())
        return solveMpGmresCoordinates(rows,columns,coefficients,coordinates,rhs,absoluteTolerance,
            relativeTolerance,digits,maximumIterations,restart,jacobi,false,stabilized);
#if defined(PENTA_HAVE_MPFR) && defined(PENTA_HAVE_MPC)
    using Json=nlohmann::json;
    const auto n=rhs.size();
    const bool matrixFree=!coordinates.empty();
    if(n<1||n>(matrixFree?128u:2048u)||maximumIterations<1||maximumIterations>10000||
       restart<1||restart>64||digits<2||digits>1000)
        throw Error(1,"Complex GMRES requires a supported order, 2 to 1000 digits, 1 to 10000 iterations and restart 1 to 64.");
    if(matrixFree&&(coordinates.size()!=n||coefficients.size()!=n||!rows.empty()||!columns.empty()))
        throw Error(1,"A matrix-free GMRES action needs matching coordinates and outputs.");
    if(!matrixFree&&(coefficients.size()>12000||rows.size()!=coefficients.size()||columns.size()!=coefficients.size()))
        throw Error(1,"Sparse GMRES requires matching coordinate vectors with at most 12000 entries.");
    for(const auto& guard:conditions())
        if(!symbols(guard.expression).empty())
            throw Error(1,"A complex GMRES operator cannot carry a coordinate-dependent domain guard.");

    auto closed=matrixFree?std::vector<Expr>{}:coefficients;
    closed.insert(closed.end(),rhs.begin(),rhs.end());
    closed.push_back(absoluteTolerance);
    closed.push_back(relativeTolerance);
    if(std::ranges::any_of(closed,[&](const Expr& value){return !symbols(value).empty();}))
        throw Error(1,"Complex GMRES coefficients, right-hand sides and tolerances must be closed.");
    std::vector<std::pair<Expr,Expr>> points;
    // Retain more digits than either subsequent MPFR evaluation. The
    // independently rebuilt residual uses 48 extra bits on the Arnoldi iterate.
    evaluateComplexPoint(*this,closed,workingBits(digits)+64,{},rounding,&points);
    ScalarContext real(false,[this](std::size_t work){tick(work);},true);
    ComplexOdeLowering lowering(real);
    const auto transfer=[&](const Expr& point) {
        return real.point(point->significand,point->exponent,point->bits);
    };
    const auto realTolerance=[&](std::size_t index) {
        const auto& [re,im]=points[index];
        if(im->significand!="0")throw Error(1,"GMRES tolerances must be real.");
        return transfer(re);
    };
    const auto stored=matrixFree?0:coefficients.size();
    std::vector<Expr> pairedRhs,operatorValues;
    pairedRhs.reserve(2*n);
    for(std::size_t i=0;i<n;++i) {
        pairedRhs.push_back(transfer(points[stored+i].first));
        pairedRhs.push_back(transfer(points[stored+i].second));
    }
    std::vector<std::string> realCoordinates;
    operatorValues.reserve(2*coefficients.size());
    if(matrixFree) {
        std::set<std::string> declared;
        for(std::size_t i=0;i<n;++i) {
            const auto name=variable(coordinates[i])->name;
            if(!declared.insert(name).second)
                throw Error(1,"Matrix-free GMRES coordinates must be distinct symbols.");
            const auto suffix=std::to_string(i+1);
            auto re=real.variable("mpc_krylov_re_"+suffix);
            auto im=real.variable("mpc_krylov_im_"+suffix);
            lowering.bind(name,{re,im});
            realCoordinates.push_back(re->name);
            realCoordinates.push_back(im->name);
        }
        for(const auto& expression:coefficients) {
            for(const auto& identifier:symbols(expression))
                if(!declared.contains(identifier))
                    throw Error(1,"A matrix-free GMRES action can use only its declared vector coordinates and closed scalars.");
            const auto parts=lowering.convert(expression);
            operatorValues.push_back(parts.real);
            operatorValues.push_back(parts.imaginary);
        }
    } else for(std::size_t i=0;i<stored;++i) {
        operatorValues.push_back(transfer(points[i].first));
        operatorValues.push_back(transfer(points[i].second));
    }

    auto report=real.solveMpGmresCoordinates(rows,columns,operatorValues,realCoordinates,pairedRhs,
        realTolerance(stored+n),realTolerance(stored+n+1),digits,maximumIterations,restart,jacobi,true,stabilized);
    auto entries=std::move(report.at("entries"));
    auto packed=Json::array();
    const auto unit=parse("I");
    for(std::size_t row=0;row<n;++row)
        packed.push_back(source(combineComplexPoint(*this,parse(entries[2*row].get<std::string>()),
            parse(entries[2*row+1].get<std::string>()),unit)));
    report["entries"]=std::move(packed);
    report["rows"]=n;
    report["representation"]="mpc_paired_krylov_solution";
    report["method"]=stabilized?"MPFR BiCGSTAB on interleaved real/imaginary coordinates":
        "Restarted MPFR GMRES on interleaved real/imaginary coordinates";
    for(const auto& condition:conditions())
        report["provenance_conditions"].push_back({{"relation",condition.relation},
            {"expression",source(condition.expression)}});
    return report;
#else
    throw Error(4,"Complex multiple-precision GMRES requires the optional MPFR and MPC backends.");
#endif
}

nlohmann::json ScalarContext::solveMpGmresCoordinates(const std::vector<std::size_t>& rows,
    const std::vector<std::size_t>& columns,const std::vector<Expr>& coefficients,
    const std::vector<std::string>& coordinates,const std::vector<Expr>& rhs,
    const Expr& absoluteTolerance,const Expr& relativeTolerance,unsigned digits,
    std::size_t maximumIterations,std::size_t restart,bool jacobi,bool paired,bool stabilized) {
#ifdef PENTA_HAVE_MPFR
    using Json=nlohmann::json;
    const auto n=rhs.size();
    const auto stride=paired?2u:1u;
    const auto order=n/stride;
    const auto coordinateCount=coefficients.size()/stride;
    const bool matrixFree=!coordinates.empty();
    if(complex()||n%stride||order<1||order>(matrixFree?128u:2048u)||maximumIterations<1||
       maximumIterations>10000||restart<1||restart>64||digits<2||digits>1000)
        throw Error(1,"MPFR GMRES requires a supported order, 2 to 1000 digits, 1 to 10000 iterations and restart 1 to 64.");
    if(matrixFree&&(coordinates.size()!=n||coefficients.size()!=n||!rows.empty()||!columns.empty()))
        throw Error(1,"A matrix-free GMRES action needs matching coordinates and outputs.");
    if(!matrixFree&&(coefficients.size()%stride||coordinateCount>12000||rows.size()!=coordinateCount||
                     columns.size()!=coordinateCount))
        throw Error(1,"Sparse GMRES requires matching coordinate vectors with at most 12000 entries.");
    std::map<std::string,std::size_t> inputs;
    std::optional<CgMatrix> matrix;
    if(matrixFree) {
        for(std::size_t i=0;i<n;++i)
            if(!inputs.emplace(variable(coordinates[i])->name,i).second)
                throw Error(1,"Matrix-free GMRES coordinates must be distinct symbols.");
        validateLinearAction(*this,coefficients,inputs);
    } else matrix=sparseCgMatrix(*this,rows,columns,order,jacobi);

    const auto bits=workingBits(digits),guardBits=bits+48;
    const auto stored=matrixFree?0:coefficients.size();
    auto closed=matrixFree?std::vector<Expr>{}:coefficients;
    closed.insert(closed.end(),rhs.begin(),rhs.end());
    closed.push_back(absoluteTolerance);
    closed.push_back(relativeTolerance);
    if(std::ranges::any_of(closed,[&](const Expr& cell){return !symbols(cell).empty();}))
        throw Error(1,"GMRES sparse values, right-hand sides and tolerances must be closed.");
    const auto blockOffset=closed.size();
    if(matrixFree&&jacobi) {
        // Differentiate only the entries in each diagonal block. The action
        // remains matrix-free even when complex conjugation couples a pair.
        for(std::size_t i=0;i<order;++i) {
            for(std::size_t column=0;column<stride;++column)
                for(std::size_t row=0;row<stride;++row)
                    closed.push_back(diff(coefficients[stride*i+row],coordinates[stride*i+column]));
        }
    }
    auto working=mpOdeVector(closed.size(),bits),guarded=mpOdeVector(closed.size(),guardBits);
    MpOdeTape workInputs(*this,bits,closed,{},{},conditions()),guardInputs(*this,guardBits,closed,{},{},conditions());
    workInputs.run({},working);
    guardInputs.run({},guarded);

    std::optional<MpOdeTape> pointAction,guardAction;
    if(matrixFree) {
        pointAction.emplace(*this,bits,coefficients,inputs,Substitutions{});
        guardAction.emplace(*this,guardBits,coefficients,inputs,Substitutions{});
    }
    if(jacobi&&!matrixFree) {
        const auto zeroDiagonal=[&](const MpOdeVector& values,std::size_t index) {
            return mpfr_zero_p(values[stride*index].value)&&
                (!paired||mpfr_zero_p(values[stride*index+1].value));
        };
        for(const auto index:matrix->diagonal)
            if(zeroDiagonal(working,index)||zeroDiagonal(guarded,index))
                throw Error(1,"Jacobi preconditioning requires every diagonal coefficient to be nonzero.");
    }
    MpOdeVector blockDeterminants;
    if(jacobi&&matrixFree) {
        if(paired) {
            blockDeterminants=mpOdeVector(order,bits);
            MpFloat guardDeterminant(guardBits);
            const auto determinant=[&](mpfr_ptr value,const MpOdeVector& entries,std::size_t first) {
                mpfr_fmms(value,entries[first].value,entries[first+3].value,
                          entries[first+2].value,entries[first+1].value,rounding);
                validatePoint(value);
            };
            for(std::size_t i=0;i<order;++i) {
                tick(4+guardBits/32);
                const auto first=blockOffset+4*i;
                determinant(blockDeterminants[i].value,working,first);
                determinant(guardDeterminant.value,guarded,first);
                if(mpfr_zero_p(blockDeterminants[i].value)||mpfr_zero_p(guardDeterminant.value))
                    throw Error(1,"Matrix-free Jacobi needs nonsingular real/imaginary diagonal blocks.");
            }
        } else {
            for(std::size_t i=0;i<order;++i)
                if(mpfr_zero_p(working[blockOffset+i].value)||mpfr_zero_p(guarded[blockOffset+i].value))
                    throw Error(1,"Matrix-free Jacobi needs a nonzero diagonal.");
        }
    }
    MpFloat negativeWorking(bits),negativeGuard(guardBits),firstComponent(bits),secondComponent(bits);
    const auto sparseAction=[&](const MpOdeVector& values,const MpOdeVector& input,MpOdeVector& output,
                                unsigned precision) {
        tick((n+stored*stride)*(1+precision/128));
        for(auto& entry:output)mpfr_set_zero(entry.value,1);
        for(const auto& item:matrix->entries) {
            const auto ar=values[stride*item.source].value,xr=input[stride*item.column].value;
            auto yr=output[stride*item.row].value;
            mpfr_fma(yr,ar,xr,yr,rounding);
            if(paired) {
                const auto ai=values[2*item.source+1].value,xi=input[2*item.column+1].value;
                auto yi=output[2*item.row+1].value;
                auto negative=precision==bits?negativeWorking.value:negativeGuard.value;
                mpfr_neg(negative,ai,rounding);
                mpfr_fma(yr,negative,xi,yr,rounding);
                mpfr_fma(yi,ar,xi,yi,rounding);
                mpfr_fma(yi,ai,xr,yi,rounding);
            }
        }
    };
#ifdef PENTA_HAVE_MPC
    std::optional<MpComplex> numerator,denominator;
    if(paired&&jacobi&&!matrixFree) {
        numerator.emplace(bits);
        denominator.emplace(bits);
    }
#endif
    const auto precondition=[&](MpOdeVector& input) {
        if(!jacobi)return;
        tick(order*stride*(1+bits/128));
        for(std::size_t i=0;i<order;++i) {
            if(matrixFree) {
                if(!paired) {
                    mpfr_div(input[i].value,input[i].value,working[blockOffset+i].value,rounding);
                    validatePoint(input[i].value);
                    continue;
                }
                const auto first=blockOffset+4*i;
                auto x=input[2*i].value,y=input[2*i+1].value;
                mpfr_fmms(firstComponent.value,working[first+3].value,x,working[first+2].value,y,rounding);
                mpfr_fmms(secondComponent.value,working[first].value,y,working[first+1].value,x,rounding);
                mpfr_div(x,firstComponent.value,blockDeterminants[i].value,rounding);
                mpfr_div(y,secondComponent.value,blockDeterminants[i].value,rounding);
                validatePoint(x);
                validatePoint(y);
                continue;
            }
            const auto index=matrix->diagonal[i];
            if(!paired)mpfr_div(input[i].value,input[i].value,working[index].value,rounding);
#ifdef PENTA_HAVE_MPC
            else {
                mpc_set_fr_fr(numerator->value,input[2*i].value,input[2*i+1].value,complexRounding);
                mpc_set_fr_fr(denominator->value,working[2*index].value,working[2*index+1].value,complexRounding);
                mpc_div(numerator->value,numerator->value,denominator->value,complexRounding);
                mpfr_set(input[2*i].value,mpc_realref(numerator->value),rounding);
                mpfr_set(input[2*i+1].value,mpc_imagref(numerator->value),rounding);
                validatePoint(input[2*i].value);
                validatePoint(input[2*i+1].value);
            }
#endif
        }
    };
    const MpMatrixAction action=[&](const MpOdeVector& input,MpOdeVector& output) {
        if(pointAction)pointAction->run(input,output);
        else sparseAction(working,input,output,bits);
        precondition(output);
    };

    auto solution=mpOdeVector(n,bits),residual=mpOdeVector(n,bits),fresh=mpOdeVector(n,guardBits);
    auto guardSolution=mpOdeVector(n,guardBits);
    MpFloat residualNorm(guardBits),rhsNorm(guardBits),threshold(guardBits),relative(guardBits),magnitude(guardBits);
    const auto inputNorm=[&](mpfr_ptr result,const MpOdeVector& values) {
        if(!paired) {
            cgInfNorm(result,values);
            return;
        }
        tick(order*(2+guardBits/64));
        mpfr_set_zero(result,1);
        for(std::size_t row=0;row<order;++row) {
            mpfr_hypot(magnitude.value,values[2*row].value,values[2*row+1].value,rounding);
            validatePoint(magnitude.value);
            mpfr_max(result,result,magnitude.value,rounding);
        }
    };
    const auto atol=guarded[stored+n].value,rtol=guarded[stored+n+1].value;
    if(mpfr_sgn(atol)<0||mpfr_sgn(rtol)<0||mpfr_cmp_ui(rtol,1)>=0||
       (mpfr_zero_p(atol)&&mpfr_zero_p(rtol)))
        throw Error(1,"GMRES requires nonnegative tolerances, with 0 <= rtol < 1 and at least one positive.");
    for(std::size_t i=0;i<n;++i)mpfr_set(fresh[i].value,guarded[stored+i].value,rounding);
    inputNorm(rhsNorm.value,fresh);
    mpfr_mul(threshold.value,rhsNorm.value,rtol,rounding);
    mpfr_max(threshold.value,threshold.value,atol,rounding);

    const auto independentResidual=[&] {
        copyMpOdeVector(guardSolution,solution);
        if(guardAction)guardAction->run(guardSolution,fresh);
        else sparseAction(guarded,guardSolution,fresh,guardBits);
        for(std::size_t i=0;i<n;++i)
            mpfr_sub(fresh[i].value,guarded[stored+i].value,fresh[i].value,rounding);
        inputNorm(residualNorm.value,fresh);
        return mpfr_cmp(residualNorm.value,threshold.value)<=0;
    };
    const auto width=stabilized?restart:std::min(restart,n);
    std::optional<MpGmresKrylov> gmres;
    std::optional<MpBiCgStabCycle> bicgstab;
    if(stabilized)bicgstab.emplace(*this,bits,n,width,action);
    else gmres.emplace(*this,bits,n,width,action);
    std::size_t iterations=0,restarts=0;
    bool converged=independentResidual();
    const char* outcome="iteration_limit";
    while(!converged&&iterations<maximumIterations) {
        if(iterations)++restarts;
        copyMpOdeVector(residual,fresh);
        precondition(residual);
        const auto advanced=bicgstab?bicgstab->advance(solution,residual,maximumIterations,iterations):
            gmres->advance(solution,residual,maximumIterations,iterations,threshold.value,!jacobi);
        converged=independentResidual();
        if(!advanced&&!converged) {
            outcome=stabilized?"bicgstab_breakdown":"arnoldi_breakdown";
            break;
        }
    }
    if(converged)outcome="converged";
    if(!mpfr_zero_p(rhsNorm.value))mpfr_div(relative.value,residualNorm.value,rhsNorm.value,rounding);
    const auto point=[&](mpfr_srcptr value){return source(storePoint(*this,value));};
    auto entries=Json::array();
    for(const auto& cell:solution)entries.push_back(point(cell.value));
    return {{"entries",std::move(entries)},{"rows",n},{"columns",1},{"execution",converged?"completed":"partial"},
        {"coverage",matrixFree?(paired?"checked_real_linear_complex_action":"checked_linear_matrix_free_action"):
            (paired?"complex_sparse_coordinate_operator":"real_sparse_coordinate_operator")},
        {"representation","mpfr_krylov_solution"},
        {"verification",converged?"guard_precision_residual_test_passed":"residual_tolerance_unmet"},
        {"evidence","numerical_residual_recomputed"},{"outcome",outcome},{"converged",converged?1:0},
        {"iterations",iterations},{"restarts",restarts},{"restart_dimension",width},
        {"working_digits",digits},{"diagnostic_bit_precision",guardBits},{"method",stabilized?"MPFR BiCGSTAB":"MPFR restarted GMRES"},
        {"operator_kind",matrixFree?"matrix_free_symbolic_tape":"sparse_coordinates"},
        {"diagnostic_norm",paired?"complex_modulus_infinity_norm":"real_infinity_norm"},
        {"preconditioner",jacobi?"jacobi":"none"},{"input_residual_inf",point(residualNorm.value)},
        {"relative_residual_inf",point(relative.value)},{"residual_threshold",point(threshold.value)},
        {"conditions",Json::array()}};
#else
    (void)rows;(void)columns;(void)coefficients;(void)coordinates;(void)rhs;
    (void)absoluteTolerance;(void)relativeTolerance;(void)digits;(void)maximumIterations;(void)restart;(void)jacobi;(void)paired;(void)stabilized;
    throw Error(4,"Multiple-precision GMRES requires the optional MPFR backend.");
#endif
}
