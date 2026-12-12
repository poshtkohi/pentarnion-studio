#ifdef PENTA_HAVE_MPFR
namespace {
using BvpJson=nlohmann::json;

std::vector<Expr> mpBoundaryExpressions(ScalarContext& context,const BvpJson& entries,std::size_t limit) {
    if(!entries.is_array()||entries.empty()||entries.size()>limit)
        throw Error(1,"Boundary-value data have an invalid length.");
    std::vector<Expr> values;
    for(const auto& entry:entries)values.push_back(context.parse(entry.get<std::string>()));
    return values;
}

void readMpBoundaryPoints(ScalarContext& context,unsigned bits,const std::vector<Expr>& sources,MpOdeVector& values) {
    for(const auto& source:sources)if(!context.symbols(source).empty())
        throw Error(1,"Boundary-value seed, tolerance and time inputs must be closed real scalars.");
    MpOdeTape tape(context,bits,sources,{},{});
    tape.run({},values);
}

Expr mpBoundaryPoint(ScalarContext& context,const BvpJson& source) {
    auto value=context.parse(source.get<std::string>());
    if(!context.symbols(value).empty())
        throw Error(1,"A boundary-value parameter must be a closed real scalar.");
    return value;
}

struct MpShooting {
    ScalarContext& ode;
    ScalarContext& boundary;
    const std::vector<Expr>& rhs;
    const std::vector<std::string>& states;
    const std::string& time;
    const std::vector<Expr>& knots;
    const std::vector<Expr>& boundaryRhs;
    const std::map<std::string,std::size_t>& endpoints;
    const std::vector<std::size_t>& boundaryIndices;
    const std::string& method;
    unsigned digits,bits;
    std::size_t maxSteps,maxIterations,samples;
    Expr atol,rtol,atolCheck,rtolCheck;
    Substitutions parameters,boundaryParameters;
    std::size_t steps=0,evaluations=0,flowEvaluations=0;
    const MpOdeVector* plane=nullptr;
    const MpOdeVector* planeOrigin=nullptr;
    mpfr_srcptr planeTarget=nullptr;

    BvpJson integrate(const MpOdeVector& nodes,std::size_t interval,bool tangent,bool verify,std::size_t sections) {
        if(steps>=maxSteps)throw Error(7,"The total MPFR boundary-value integration step limit was reached.");
        const auto width=states.size(),offset=interval*width;
        std::vector<Expr> initial,times{knots[interval]};
        for(std::size_t j=0;j<width;++j)initial.push_back(storePoint(ode,nodes[offset+j].value));
        const auto dt=ode.sub(knots[interval+1],knots[interval]);
        for(std::size_t i=1;i<sections;++i) {
            const auto fraction=ode.rational(std::to_string(i)+"/"+std::to_string(sections));
            times.push_back(ode.add(knots[interval],ode.mul(dt,fraction)));
        }
        times.push_back(knots[interval+1]);
        ++flowEvaluations;
        auto result=ode.integrateMpOde(rhs,states,time,initial,times,verify?atolCheck:atol,verify?rtolCheck:rtol,
                                      parameters,digits,maxSteps-steps,tangent,method);
        steps+=result.at("accepted_steps").get<std::size_t>()+result.at("rejected_steps").get<std::size_t>();
        evaluations+=result.at("field_evaluations").get<std::size_t>();
        if(result.at("outcome")!="reached_last_sample")
            throw Error(result.at("outcome")=="work_limit"?7:2,
                        "MPFR BVP shooting could not reach a knot: "+result.at("diagnostic").get<std::string>());
        return result;
    }

    MpOdeVector defects(const MpOdeVector& nodes,MpOdeTape& boundaryTape,MpOdeVector* jacobian) {
        const auto width=states.size(),size=nodes.size();
        auto residual=mpOdeVector(size,bits);
        for(std::size_t i=0;i+1<knots.size();++i) {
            const auto shot=integrate(nodes,i,jacobian!=nullptr,false,1);
            auto values=mpOdeVector(width,bits);
            const auto& points=shot.at("entries");
            readMpBoundaryPoints(ode,bits,mpBoundaryExpressions(ode,
                BvpJson(std::vector<BvpJson>(points.end()-width,points.end())),width),values);
            for(std::size_t j=0;j<width;++j)
                mpfr_sub(residual[i*width+j].value,values[j].value,nodes[(i+1)*width+j].value,rounding);
            if(!jacobian)continue;
            auto coefficients=mpOdeVector(width*width,bits);
            const auto& tangent=shot.at("tangent_entries");
            readMpBoundaryPoints(ode,bits,mpBoundaryExpressions(ode,
                BvpJson(std::vector<BvpJson>(tangent.end()-width*width,tangent.end())),width*width),coefficients);
            for(std::size_t j=0;j<width;++j) {
                const auto row=(i*width+j)*size;
                for(std::size_t k=0;k<width;++k)
                    mpfr_set((*jacobian)[row+i*width+k].value,coefficients[j*width+k].value,rounding);
                mpfr_set_si((*jacobian)[row+(i+1)*width+j].value,-1,rounding);
            }
        }
        const auto values=evaluateBoundary(nodes,boundaryTape,jacobian!=nullptr);
        const auto count=boundaryRhs.size(),columns=boundaryIndices.size();
        for(std::size_t i=0;i<count;++i) {
            mpfr_set(residual[size-width+i].value,values[i].value,rounding);
            if(!jacobian)continue;
            const auto row=(size-width+i)*size;
            for(std::size_t j=0;j<columns;++j)
                mpfr_set((*jacobian)[row+boundaryIndices[j]].value,values[count+i*columns+j].value,rounding);
        }
        if(plane) {
            planeResidual(residual.back().value,nodes);
            if(jacobian)for(std::size_t j=0;j<size;++j)
                mpfr_set((*jacobian)[(size-1)*size+j].value,plane->at(j).value,rounding);
        }
        return residual;
    }

    void planeResidual(mpfr_ptr result,const MpOdeVector& nodes) const {
        MpFloat term(bits);
        mpfr_neg(result,planeTarget,rounding);
        for(std::size_t i=0;i<nodes.size();++i) {
            if(mpfr_zero_p(plane->at(i).value))continue;
            mpfr_set(term.value,nodes[i].value,rounding);
            if(planeOrigin)mpfr_sub(term.value,term.value,planeOrigin->at(i).value,rounding);
            mpfr_mul(term.value,term.value,plane->at(i).value,rounding);
            mpfr_add(result,result,term.value,rounding);
        }
    }

    MpOdeVector evaluateBoundary(const MpOdeVector& nodes,MpOdeTape& tape,bool derivative) const {
        const auto columns=boundaryIndices.size(),count=boundaryRhs.size();
        auto arguments=mpOdeVector(columns,bits);
        auto values=mpOdeVector(derivative?count*(1+columns):states.size(),bits);
        for(std::size_t i=0;i<columns;++i)
            mpfr_set(arguments[i].value,nodes[boundaryIndices[i]].value,rounding);
        tape.run(arguments,values);
        if(plane&&!derivative)planeResidual(values.back().value,nodes);
        return values;
    }

    BvpJson solve(MpOdeVector& nodes,mpfr_srcptr tolerance,const std::vector<std::string>& endpointOrder) {
        const auto size=nodes.size(),width=states.size();
        auto equations=boundaryRhs;
        for(const auto& equation:boundaryRhs)
            for(const auto& id:endpointOrder)equations.push_back(boundary.diff(equation,id));
        MpOdeTape tape(boundary,bits,equations,endpoints,boundaryParameters,boundary.conditions());
        MpOdeTape values(boundary,bits,boundaryRhs,endpoints,boundaryParameters,boundary.conditions());
        MpLinearFactors factors(size,bits);
        auto correction=mpOdeVector(size,bits),trial=mpOdeVector(size,bits),right=mpOdeVector(size,bits);
        MpFloat norm(bits),scale(bits),rankTolerance(bits),roundoff(bits),trialNorm(bits),temporary(bits);
        std::string status="iteration_limit";
        auto history=BvpJson::array();
        std::size_t iterations=0;
        for(;iterations<=maxIterations;++iterations) {
            for(auto& entry:factors.values)mpfr_set_zero(entry.value,1);
            const auto residual=defects(nodes,tape,&factors.values);
            mpMatrixNorm(norm.value,residual,size,1);
            mpMatrixNorm(scale.value,factors.values,size,size);
            mpLinearRankThreshold(rankTolerance.value,roundoff.value,scale.value,bits,size);
            factors.reset();
            factors.factor(ode,rankTolerance.value);
            history.push_back(sourcePoint(norm.value));
            if(factors.numericalRank!=size){status="rank_deficient";break;}
            if(mpfr_cmp(norm.value,tolerance)<=0){status="candidate";break;}
            if(iterations==maxIterations)break;
            for(std::size_t i=0;i<size;++i)mpfr_neg(right[i].value,residual[i].value,rounding);
            factors.solve(ode,right,1,correction);
            bool accepted=false;
            for(unsigned power=0;power<10;++power) {
                for(std::size_t i=0;i<size;++i) {
                    mpfr_div_2ui(temporary.value,correction[i].value,power,rounding);
                    mpfr_add(trial[i].value,nodes[i].value,temporary.value,rounding);
                }
                try {
                    const auto candidate=defects(trial,values,nullptr);
                    mpMatrixNorm(trialNorm.value,candidate,size,1);
                } catch(const Error& error) {
                    if(error.status!=2)throw;
                    continue;
                }
                if(mpfr_less_p(trialNorm.value,norm.value)){
                    nodes.swap(trial);
                    accepted=true;
                    break;
                }
            }
            if(!accepted){status="line_search_failed";break;}
        }
        auto independent=mpOdeVector(size,bits);
        copyMpOdeVector(independent,nodes);
        auto times=BvpJson::array(),entries=BvpJson::array(),nodeEntries=BvpJson::array(),mesh=BvpJson::array();
        for(const auto& node:nodes)nodeEntries.push_back(sourcePoint(node.value));
        for(const auto& knot:knots)mesh.push_back(ode.source(knot));
        MpFloat continuity(bits),boundaryError(bits);
        mpfr_set_zero(continuity.value,1);
        for(std::size_t i=0;i+1<knots.size();++i) {
            const auto shot=integrate(nodes,i,false,true,samples);
            const auto& points=shot.at("entries");
            const auto& clock=shot.at("times");
            const auto skip=i?std::size_t{1}:std::size_t{0};
            for(std::size_t j=skip;j<clock.size();++j){
                times.push_back(clock[j]);
                for(std::size_t k=0;k<width;++k)entries.push_back(points[j*width+k]);
            }
            auto last=mpOdeVector(width,bits);
            readMpBoundaryPoints(ode,bits,mpBoundaryExpressions(ode,
                BvpJson(std::vector<BvpJson>(points.end()-width,points.end())),width),last);
            const auto offset=(i+1)*width;
            for(std::size_t j=0;j<width;++j) {
                mpfr_set(independent[offset+j].value,last[j].value,rounding);
                mpfr_sub(temporary.value,last[j].value,nodes[offset+j].value,rounding);
                mpfr_abs(temporary.value,temporary.value,rounding);
                mpfr_max(continuity.value,continuity.value,temporary.value,rounding);
            }
        }
        const auto boundaryResidual=evaluateBoundary(independent,values,false);
        mpMatrixNorm(boundaryError.value,boundaryResidual,width,1);
        const bool verified=status=="candidate"&&mpfr_cmp(boundaryError.value,tolerance)<=0&&
            mpfr_cmp(continuity.value,tolerance)<=0;
        if(status=="candidate")status=verified?"converged":"residual_verification_failed";
        return {{"outcome",status},{"verified",verified?1:0},{"method",method},{"digits",digits},
                {"iterations",iterations},{"flow_evaluations",flowEvaluations},{"steps",steps},
                {"field_evaluations",evaluations},{"columns",width},{"boundary_residual",sourcePoint(boundaryError.value)},
                {"continuity_residual",sourcePoint(continuity.value)},{"history",std::move(history)},
                {"knots",std::move(mesh)},{"node_states",std::move(nodeEntries)},{"times",std::move(times)},
                {"entries",std::move(entries)}};
    }

    std::string sourcePoint(mpfr_srcptr point) {return ode.source(storePoint(ode,point));}
};
BvpJson continueMpArc(MpShooting& shooting,const BvpJson& request,const std::vector<std::string>& endpointOrder,
                       mpfr_srcptr tolerance,MpOdeVector& nodes) {
    const auto dimension=shooting.states.size(),count=nodes.size();
    const auto bits=shooting.bits;
    auto& context=shooting.ode;
    const auto coordinate=request.value("arclength_coordinate",0u);
    const auto steps=request.value("arclength_steps",0u);
    if(coordinate<1||coordinate>dimension||steps<1||steps>32||
       !context.isZero(context.simplify(shooting.rhs[coordinate-1])))
        throw Error(1,"Pseudo-arclength requires a zero-rate state coordinate and one to 32 steps.");
    const auto previous=mpBoundaryExpressions(context,request.at("arclength_previous"),count);
    const auto current=mpBoundaryExpressions(context,request.at("arclength_current"),count);
    if(previous.size()!=count||current.size()!=count)
        throw Error(1,"Both pseudo-arclength seed matrices must match the declared knot mesh.");
    const auto pathStep=mpBoundaryPoint(context,request.at("arclength_step"));
    auto value=mpOdeVector(1,bits);
    readMpBoundaryPoints(context,bits,{pathStep},value);
    const auto ds=value.front().value;
    if(mpfr_sgn(ds)<=0)throw Error(1,"The pseudo-arclength step must be positive.");
    auto gradient=mpOdeVector(count,bits),prior=mpOdeVector(count,bits),reference=mpOdeVector(count,bits);
    MpFloat target(bits),length(bits),term(bits);
    shooting.plane=&gradient;
    shooting.planeTarget=target.value;
    auto parameters=BvpJson::array(),states=BvpJson::array();
    const auto append=[&](const MpOdeVector& z) {
        parameters.push_back(shooting.sourcePoint(z[coordinate-1].value));
        for(std::size_t j=0;j<dimension;++j)states.push_back(shooting.sourcePoint(z[j].value));
    };
    const auto seed=[&](const std::vector<Expr>& guess,MpOdeVector& z) {
        readMpBoundaryPoints(context,bits,guess,z);
        mpfr_set(target.value,z[coordinate-1].value,rounding);
        auto result=shooting.solve(z,tolerance,endpointOrder);
        if(result.at("verified")==1)append(z);
        else {
            result["arclength_seed_outcome"]=result.at("outcome");
            result["outcome"]="arclength_seed_failed";
        }
        return result;
    };
    mpfr_set_ui(gradient[coordinate-1].value,1,rounding);
    auto result=seed(previous,prior);
    if(result.at("verified")==1)result=seed(current,reference);
    std::size_t completed=0;
    if(result.at("verified")==1) {
        shooting.planeOrigin=&reference;
        mpfr_set(target.value,ds,rounding);
        for(;completed<steps;++completed) {
            mpfr_set_zero(length.value,1);
            for(std::size_t j=0;j<count;++j) {
                mpfr_sub(gradient[j].value,reference[j].value,prior[j].value,rounding);
                mpfr_sqr(term.value,gradient[j].value,rounding);
                mpfr_add(length.value,length.value,term.value,rounding);
            }
            if(mpfr_zero_p(length.value)) {
                result["outcome"]="arclength_zero_secant";
                result["verified"]=0;
                break;
            }
            mpfr_sqrt(length.value,length.value,rounding);
            for(std::size_t j=0;j<count;++j) {
                mpfr_div(gradient[j].value,gradient[j].value,length.value,rounding);
                mpfr_mul(term.value,gradient[j].value,ds,rounding);
                mpfr_add(nodes[j].value,reference[j].value,term.value,rounding);
            }
            try {
                result=shooting.solve(nodes,tolerance,endpointOrder);
            } catch(const Error& error) {
                if(error.status!=2&&error.status!=7)throw;
                result["outcome"]=error.status==7?"arclength_work_limit":"arclength_domain_limit";
                result["verified"]=0;
                break;
            }
            if(result.at("verified")!=1)break;
            prior.swap(reference);
            reference.swap(nodes);
            append(reference);
        }
    }
    result["flow_evaluations"]=shooting.flowEvaluations;
    result["field_evaluations"]=shooting.evaluations;
    result["steps"]=shooting.steps;
    result["arclength_completed"]=completed;
    result["arclength_parameters"]=std::move(parameters);
    result["arclength_initial"]=std::move(states);
    result["continuation_completed"]=0;
    result["continuation_values"]=BvpJson::array();
    result["continuation_initial"]=BvpJson::array();
    return result;
}
} // namespace
#endif

nlohmann::json ScalarContext::integrateMpBoundary(const nlohmann::json& request) {
#ifdef PENTA_HAVE_MPFR
    if(complex())throw Error(1,"MPFR boundary shooting requires real coordinates.");
    const auto digits=request.value("digits",50u),bits=workingBits(digits);
    const auto maxSteps=request.value("max_steps",8192u),maxIterations=request.value("max_iterations",20u);
    const auto samples=request.value("samples_per_interval",4u);
    const auto method=request.value("method",std::string("midpoint"));
    const auto states=request.at("states").get<std::vector<std::string>>();
    const auto time=request.at("time").get<std::string>();
    const auto width=states.size();
    auto knots=mpBoundaryExpressions(*this,request.at("knots"),13);
    const auto size=width*knots.size();
    const bool arclength=request.contains("arclength_previous");
    if(width<1||width>16||knots.size()<2||size>64||(arclength&&width<2)||
       maxSteps<1||maxSteps>100000||maxIterations<1||maxIterations>80||samples<1||samples>32||
       (method!="midpoint"&&method!="radau"&&method!="radau7"))
        throw Error(1,"Invalid MPFR BVP coordinate layout, integration method or resource options.");
    auto clocks=mpOdeVector(knots.size(),bits);
    readMpBoundaryPoints(*this,bits,knots,clocks);
    for(std::size_t i=0;i<knots.size();++i) {
        if(i&&mpfr_cmp(clocks[i-1].value,clocks[i].value)>=0)
            throw Error(1,"The MPFR BVP knots must increase at working precision.");
        knots[i]=storePoint(*this,clocks[i].value);
    }

    ScalarContext boundary(false,[&](std::size_t work){tick(work);},approximate());
    const auto guards=request.value("boundary_conditions",BvpJson::array());
    if(!guards.is_array()||guards.size()>128)throw Error(1,"Too many symbolic boundary conditions.");
    for(const auto& item:guards)
        boundary.condition(item.at("relation").get<std::string>(),boundary.parse(item.at("expression").get<std::string>()));
    const auto rhs=mpBoundaryExpressions(*this,request.at("entries"),width);
    const auto boundaryRhs=mpBoundaryExpressions(boundary,request.at("boundary"),width);
    const auto initial=mpBoundaryExpressions(*this,request.at("initial"),width);
    if(rhs.size()!=width||boundaryRhs.size()!=width-(arclength?1:0)||initial.size()!=width)
        throw Error(1,"Use one residual per coordinate, or one fewer when pseudo-arclength supplies the last equation.");
    std::vector<std::string> endpointOrder;
    std::vector<std::size_t> boundaryIndices;
    if(request.contains("node_symbols")) {
        endpointOrder=request.at("node_symbols").get<std::vector<std::string>>();
        if(endpointOrder.size()!=size||request.contains("left_state")||request.contains("right_state"))
            throw Error(1,"Use node_symbols for every node and state, or two endpoint symbol vectors.");
        for(std::size_t i=0;i<size;++i)boundaryIndices.push_back(i);
    } else {
        endpointOrder=request.at("left_state").get<std::vector<std::string>>();
        const auto right=request.at("right_state").get<std::vector<std::string>>();
        if(endpointOrder.size()!=width||right.size()!=width)
            throw Error(1,"The endpoint symbol vectors must match the state dimension.");
        endpointOrder.insert(endpointOrder.end(),right.begin(),right.end());
        for(std::size_t i=0;i<width;++i)boundaryIndices.push_back(i);
        for(std::size_t i=0;i<width;++i)boundaryIndices.push_back(size-width+i);
    }
    std::map<std::string,std::size_t> endpoints;
    for(std::size_t i=0;i<endpointOrder.size();++i)
        if(!endpoints.emplace(boundary.variable(endpointOrder[i])->name,i).second)
            throw Error(1,"Left and right boundary symbols must be distinct.");

    const auto atol=parse(request.value("atol",method=="midpoint"?std::string("1e-26"):std::string("1e-13")));
    const auto rtol=parse(request.value("rtol",std::string("0")));
    const auto tol=parse(request.value("tolerance",method=="midpoint"?std::string("1e-20"):std::string("1e-10")));
    auto tolerances=mpOdeVector(3,bits);
    readMpBoundaryPoints(*this,bits,{atol,rtol,tol},tolerances);
    if(mpfr_sgn(tolerances[0].value)<=0||mpfr_sgn(tolerances[1].value)<0||
       mpfr_sgn(tolerances[2].value)<=0)
        throw Error(1,"Use positive absolute and residual tolerances and a nonnegative relative tolerance.");
    const auto quarter=rational("1/4");
    MpShooting shooting{*this,boundary,rhs,states,time,knots,boundaryRhs,endpoints,boundaryIndices,method,
                         digits,bits,maxSteps,maxIterations,samples,atol,rtol,mul(atol,quarter),mul(rtol,quarter),{},{}};
    const auto params=request.value("parameters",BvpJson::object());
    if(!params.is_object()||params.size()>64)throw Error(1,"Use a record of at most 64 MPFR BVP parameters.");
    const auto bind=[&](const std::string& name,const BvpJson& value) {
        if(name==time||std::ranges::find(states,name)!=states.end()||endpoints.contains(name))
            throw Error(1,"A BVP parameter cannot be a state, clock or endpoint identifier.");
        shooting.parameters.insert_or_assign(name,mpBoundaryPoint(*this,value));
        shooting.boundaryParameters.insert_or_assign(name,mpBoundaryPoint(boundary,value));
    };
    for(const auto& [name,value]:params.items())bind(name,value);
    auto nodes=mpOdeVector(size,bits);
    const auto arcSettings={"arclength_previous","arclength_current","arclength_steps",
                            "arclength_step","arclength_coordinate"};
    if(std::ranges::any_of(arcSettings,[&](const auto* key){return request.contains(key)!=arclength;}))
        throw Error(1,"Supply all pseudo-arclength options together.");
    if(arclength) {
        if(request.contains("continuation_values")||request.contains("continuation_parameter")||request.contains("node_guess"))
            throw Error(1,"Use pseudo-arclength seed matrices in place of node_guess or fixed-parameter continuation.");
        return continueMpArc(shooting,request,endpointOrder,tolerances[2].value,nodes);
    }
    if(request.contains("node_guess")) {
        const auto guess=mpBoundaryExpressions(*this,request.at("node_guess"),size);
        if(guess.size()!=size)throw Error(1,"The boundary-value node guess must match the knot and state counts.");
        readMpBoundaryPoints(*this,bits,guess,nodes);
    } else {
        auto seed=mpOdeVector(width,bits);
        readMpBoundaryPoints(*this,bits,initial,seed);
        for(std::size_t i=0;i<size;++i)mpfr_set(nodes[i].value,seed[i%width].value,rounding);
    }

    const auto branch=request.value("continuation_values",BvpJson::array());
    const auto parameter=request.value("continuation_parameter",std::string{});
    if(!branch.is_array()||branch.size()>32||parameter.empty()!=branch.empty())
        throw Error(1,"Supply a named continuation parameter and a list of one to 32 values together.");
    auto branchParameters=BvpJson::array(),branchLeft=BvpJson::array();
    BvpJson result;
    for(std::size_t i=0;i<std::max<std::size_t>(1,branch.size());++i) {
        if(!branch.empty())bind(parameter,branch.at(i));
        result=shooting.solve(nodes,tolerances[2].value,endpointOrder);
        if(result.at("verified")!=1)break;
        if(!branch.empty()) {
            auto value=mpOdeVector(1,bits);
            readMpBoundaryPoints(*this,bits,{shooting.parameters.at(parameter)},value);
            branchParameters.push_back(shooting.sourcePoint(value[0].value));
            for(std::size_t j=0;j<width;++j)branchLeft.push_back(shooting.sourcePoint(nodes[j].value));
        }
    }
    result["arclength_completed"]=0;
    result["arclength_parameters"]=BvpJson::array();
    result["arclength_initial"]=BvpJson::array();
    result["arclength_seed_outcome"]="";
    result["continuation_completed"]=branchParameters.size();
    result["continuation_values"]=std::move(branchParameters);
    result["continuation_initial"]=std::move(branchLeft);
    return result;
#else
    (void)request;
    throw Error(4,"MPFR boundary-value support is unavailable in this build.");
#endif
}
