// Included after the rigorously enclosed regular Fuchsian transport.
namespace fuchsian_singular_connection {
using fuchsian_transport::Matrix;
using fuchsian_transport::Point;

std::vector<Point> readComplexEntries(ScalarContext& context,const Json& real,const Json& imaginary,
                                     std::size_t count) {
    if(!real.is_array()||real.size()!=count||!imaginary.is_array()||
       (!imaginary.empty()&&imaginary.size()!=count))
        throw Error(1,"Use matching real and imaginary rational matrix entries.");
    std::vector<Point> values(count);
    for(std::size_t i=0;i<count;++i) {
        readRational(context,real.at(i),values[i].x.value,512);
        if(!imaginary.empty())readRational(context,imaginary.at(i),values[i].y.value,512);
    }
    return values;
}

void addProduct(Point& result,const Point& a,const Point& b,Rational& scratch) {
    fmpq_mul(scratch.value,a.x.value,b.x.value);
    fmpq_add(result.x.value,result.x.value,scratch.value);
    fmpq_mul(scratch.value,a.y.value,b.y.value);
    fmpq_sub(result.x.value,result.x.value,scratch.value);
    fmpq_mul(scratch.value,a.x.value,b.y.value);
    fmpq_add(result.y.value,result.y.value,scratch.value);
    fmpq_mul(scratch.value,a.y.value,b.x.value);
    fmpq_add(result.y.value,result.y.value,scratch.value);
}

bool commutesWithEndpoint(ScalarContext& context,std::span<const Point> residues,
                          const Point* endpoint,std::size_t dimension) {
    const auto square=dimension*dimension;
    Rational scratch;
    for(std::size_t at=0;at<residues.size();at+=square) {
        const auto* other=residues.data()+at;
        if(other==endpoint)continue;
        for(std::size_t row=0;row<dimension;++row)for(std::size_t column=0;column<dimension;++column) {
            Point left,right;
            context.tick(dimension);
            for(std::size_t k=0;k<dimension;++k) {
                addProduct(left,endpoint[row*dimension+k],other[k*dimension+column],scratch);
                addProduct(right,other[row*dimension+k],endpoint[k*dimension+column],scratch);
            }
            if(!fuchsian_transport::equal(left,right))return false;
        }
    }
    return true;
}

struct EndpointData {
    std::vector<Point> basis,exponents,differences,jordan;
    slong maxRealDifference=0;
    std::size_t jordanIndex=1;
    bool commutingResonance=false,logarithmic=false;
};

EndpointData readEndpointData(ScalarContext& context,const Json& request,const std::string& side,
                              std::size_t dimension,const Point* residue,std::span<const Point> residues) {
    const auto square=dimension*dimension;
    const auto basisKey=side+"_basis",exponentKey=side+"_exponents";
    if(!request.contains(basisKey)||!request.contains(exponentKey))
        throw Error(1,"Supply both endpoint eigenbases and their matching exponents.");
    auto basis=readComplexEntries(context,request.at(basisKey),request.value(basisKey+"_imaginary",Json::array()),
                                  square);
    const auto& entries=request.at(exponentKey);
    const auto columns=request.value(exponentKey+"_columns",1u);
    if((columns!=1&&columns!=2)||!entries.is_array()||entries.size()!=dimension*columns)
        throw Error(1,"Use an exact real exponent column or one [real, imaginary] pair per eigenvector.");
    std::vector<Point> exponents(dimension),differences(square);
    for(std::size_t i=0;i<dimension;++i) {
        if(columns==2) {
            auto value=fuchsian_transport::readPoint(context,entries,2*i);
            fmpq_set(exponents[i].x.value,value.x.value);
            fmpq_set(exponents[i].y.value,value.y.value);
        } else readRational(context,entries.at(i),exponents[i].x.value,512);
        const auto& exponent=exponents[i];
        if(fmpq_cmp_si(exponent.x.value,-16)<0||fmpq_cmp_si(exponent.x.value,16)>0||
           fmpq_cmp_si(exponent.y.value,-16)<0||fmpq_cmp_si(exponent.y.value,16)>0)
            throw Error(1,"Endpoint exponent coordinates must be within [-16, 16].");
    }

    std::vector<Point> jordan(square);
    std::size_t jordanIndex=1;
    const auto jordanKey=side+"_jordan";
    if(request.contains(jordanKey+"_imaginary")&&!request.contains(jordanKey))
        throw Error(1,"An imaginary Jordan block requires a matching real block.");
    if(request.contains(jordanKey)) {
        jordan=readComplexEntries(context,request.at(jordanKey),
            request.value(jordanKey+"_imaginary",Json::array()),square);
        std::vector<std::size_t> chains(dimension,1);
        for(std::size_t row=0;row<dimension;++row)for(std::size_t column=0;column<dimension;++column) {
            context.tick();
            const auto& entry=jordan[row*dimension+column];
            if(fmpq_is_zero(entry.x.value)&&fmpq_is_zero(entry.y.value))continue;
            if(row>=column||!fuchsian_transport::equal(exponents[row],exponents[column]))
                throw Error(1,"The "+side+" Jordan block must be strictly upper triangular within each equal exponent group.");
            chains[column]=std::max(chains[column],chains[row]+1);
            jordanIndex=std::max(jordanIndex,chains[column]);
        }
    }

    Rational scratch;
    slong maxRealDifference=0;
    bool resonant=false;
    for(std::size_t row=0;row<dimension;++row) for(std::size_t column=0;column<dimension;++column) {
        const auto index=row*dimension+column;
        context.tick(dimension);
        Point image,expected;
        for(std::size_t k=0;k<dimension;++k)
            addProduct(image,residue[row*dimension+k],basis[k*dimension+column],scratch);
        addProduct(expected,basis[index],exponents[column],scratch);
        for(std::size_t k=0;k<column&&jordanIndex>1;++k)
            addProduct(expected,basis[row*dimension+k],jordan[k*dimension+column],scratch);
        if(!fuchsian_transport::equal(image,expected))
            throw Error(1,"The "+side+(jordanIndex>1?" basis fails the exact generalized residue identity A*S=S*(D+J).":
                " eigenbasis and exponent data fail the exact residue eigenvector identity."));
        auto& difference=differences[index];
        fuchsian_transport::difference(difference,exponents[row],exponents[column]);
        resonant=resonant||(fmpq_is_zero(difference.y.value)&&fmpq_sgn(difference.x.value)>0&&
                           fmpz_is_one(fmpq_denref(difference.x.value)));
        while(fmpq_cmp_si(difference.x.value,maxRealDifference)>0)++maxRealDifference;
    }
    const auto commuting=resonant&&jordanIndex==1&&commutesWithEndpoint(context,residues,residue,dimension);
    return {std::move(basis),std::move(exponents),std::move(differences),std::move(jordan),
            maxRealDifference,jordanIndex,commuting,resonant&&!commuting};
}

void logarithmAtAnchor(acb_t output,const Point& displacement,int cutSide,slong bits) {
    ComplexBall z;
    fuchsian_transport::toBall(z.value,displacement,bits);
    if(fmpq_sgn(displacement.x.value)<0&&fmpq_is_zero(displacement.y.value)) {
        arb_neg(acb_realref(z.value),acb_realref(z.value));
        arb_log(acb_realref(output),acb_realref(z.value),bits);
        arb_const_pi(acb_imagref(output),bits);
        if(cutSide<0)arb_neg(acb_imagref(output),acb_imagref(output));
        return;
    }
    acb_log(output,z.value,bits);
}

void toMatrix(Matrix& out,const Point* entries,slong order,slong bits) {
    for(slong row=0;row<order;++row)for(slong column=0;column<order;++column)
        fuchsian_transport::toBall(acb_mat_entry(out.value,row,column),entries[row*order+column],bits);
}

std::string endpointFrame(ScalarContext& context,Matrix& frame,slong& seriesOrder,const Point& anchor,
                          std::size_t endpoint,std::span<const Point> poles,std::span<const Point> residues,
                          const EndpointData& endpointData,int cutSide,slong bits,slong workingBits) {
    const auto order=acb_mat_nrows(frame.value);
    const auto square=static_cast<std::size_t>(order*order);
    const auto& centre=poles[endpoint];
    std::vector<Point> otherPoles;
    otherPoles.reserve(poles.size()-1);
    for(std::size_t i=0;i<poles.size();++i)if(i!=endpoint)otherPoles.push_back(poles[i]);
    Point displacement;
    if(fuchsian_transport::equal(centre,anchor)||
       !fuchsian_transport::shortStep(displacement,centre,anchor,otherPoles))
        return "anchor_outside_frobenius_disk";

    Matrix basis(order),inverseBasis(order),matrix(order),buffer(order);
    toMatrix(basis,endpointData.basis.data(),order,workingBits);
    if(!acb_mat_inv(inverseBasis.value,basis.value,workingBits))
        return "eigenbasis_invertibility_not_verified";
    Magnitude normSum,norm;
    ComplexBall displacementBall,denominator;
    fuchsian_transport::toBall(displacementBall.value,displacement,workingBits);
    std::vector<std::unique_ptr<fuchsian_transport::LocalPole>> local;
    for(std::size_t i=0;i<poles.size();++i) {
        if(i==endpoint)continue;
        Point separation;
        fuchsian_transport::difference(separation,centre,poles[i]);
        fuchsian_transport::toBall(denominator.value,separation,workingBits);
        if(acb_contains_zero(denominator.value))return "inconclusive";
        auto item=std::make_unique<fuchsian_transport::LocalPole>(order);
        toMatrix(matrix,residues.data()+i*square,order,workingBits);
        acb_mat_mul(buffer.value,matrix.value,basis.value,workingBits);
        acb_mat_mul(matrix.value,inverseBasis.value,buffer.value,workingBits);
        acb_mat_bound_inf_norm(norm.value,matrix.value);
        mag_add(normSum.value,normSum.value,norm.value);
        acb_div(item->ratio.value,displacementBall.value,denominator.value,workingBits);
        acb_mat_scalar_mul_acb(item->residueTimesRatio.value,matrix.value,item->ratio.value,workingBits);
        acb_neg(item->ratio.value,item->ratio.value);
        local.push_back(std::move(item));
    }
    if(mag_cmp_2exp_si(normSum.value,8)>0)return "transformed_residue_norm_limit";
    Magnitude coupling;
    mag_set_ui(norm.value,3);
    mag_div(coupling.value,normSum.value,norm.value);
    const bool hasJordan=endpointData.jordanIndex>1;
    Matrix jordan(order),inverseDivisors(order),correction(order);
    if(hasJordan) {
        toMatrix(jordan,endpointData.jordan.data(),order,workingBits);
        acb_mat_bound_inf_norm(norm.value,jordan.value);
        mag_mul_2exp_si(norm.value,norm.value,1);
        mag_add(coupling.value,coupling.value,norm.value);
    }
    slong seedOrder=endpointData.maxRealDifference;
    const auto enlargeSeed=[&] {
        if(mag_cmp_2exp_si(coupling.value,9)>0)return false;
        mag_set_ui(norm.value,static_cast<ulong>(seedOrder-endpointData.maxRealDifference));
        while(mag_cmp(coupling.value,norm.value)>0) {
            ++seedOrder;
            mag_set_ui(norm.value,static_cast<ulong>(seedOrder-endpointData.maxRealDifference));
        }
        return true;
    };
    if(!enlargeSeed())return "resonance_coupling_limit";

    // H transforms (D+J)/t+B(t) to (D+J+sum R_m t^m)/t. Choose the
    // entire resonant block of H_n to be zero and put its forcing in R_n.
    // For n>Dmax+2||J|| the inverse homological norm is at most
    // 1/(n-Dmax-2||J||). The weighted convolutions contribute
    // K/3+sum 2^m||R_m||, so n>seedOrder propagates ||H_n|| <= M 2^-n.
    struct Resonance {
        slong index;
        Matrix matrix;
    };
    std::vector<Resonance> resonances;
    std::deque<Matrix> history;
    Matrix coefficient(order),total(order),product(order),sum(order);
    acb_mat_one(coefficient.value);
    acb_mat_one(total.value);
    if(endpointData.logarithmic) {
        history.emplace_back(order);
        acb_mat_one(history.back().value);
    }
    Magnitude majorant,tail;
    mag_one(majorant.value);
    const auto target=-bits-24;
    Point divisor;
    ComplexBall divisorBall;
    for(slong n=1;n<=1024;++n) {
        context.tick(1+square+(local.size()+resonances.size())*square*static_cast<std::size_t>(order));
        acb_mat_zero(sum.value);
        for(auto& pole:local) {
            acb_mat_scalar_mul_acb(pole->quotient.value,pole->quotient.value,pole->ratio.value,workingBits);
            acb_mat_add(pole->quotient.value,pole->quotient.value,coefficient.value,workingBits);
            acb_mat_mul(product.value,pole->residueTimesRatio.value,pole->quotient.value,workingBits);
            acb_mat_add(sum.value,sum.value,product.value,workingBits);
        }
        for(const auto& resonance:resonances) {
            const auto lag=static_cast<std::size_t>(resonance.index);
            acb_mat_mul(product.value,history[history.size()-lag].value,resonance.matrix.value,workingBits);
            acb_mat_sub(sum.value,sum.value,product.value,workingBits);
        }
        bool hasResonance=false;
        if(hasJordan)acb_mat_zero(inverseDivisors.value);
        for(slong row=0;row<order;++row)for(slong column=0;column<order;++column) {
            const auto& difference=endpointData.differences[static_cast<std::size_t>(row*order+column)];
            if(endpointData.commutingResonance&&(!fmpq_is_zero(difference.x.value)||!fmpq_is_zero(difference.y.value))) {
                // Exact commutation forces every Taylor coefficient to preserve the endpoint eigenspaces.
                acb_zero(acb_mat_entry(coefficient.value,row,column));
                continue;
            }
            fmpq_sub_si(divisor.x.value,difference.x.value,n);
            fmpq_neg(divisor.x.value,divisor.x.value);
            fmpq_neg(divisor.y.value,difference.y.value);
            if(fmpq_is_zero(divisor.x.value)&&fmpq_is_zero(divisor.y.value)) {
                if(!hasResonance)resonances.push_back({n,Matrix(order)});
                hasResonance=true;
                acb_set(acb_mat_entry(resonances.back().matrix.value,row,column),acb_mat_entry(sum.value,row,column));
                acb_zero(acb_mat_entry(coefficient.value,row,column));
                continue;
            }
            fuchsian_transport::toBall(divisorBall.value,divisor,workingBits);
            if(acb_contains_zero(divisorBall.value))return "inconclusive";
            acb_div(acb_mat_entry(coefficient.value,row,column),acb_mat_entry(sum.value,row,column),
                    divisorBall.value,workingBits);
            if(hasJordan)acb_inv(acb_mat_entry(inverseDivisors.value,row,column),divisorBall.value,workingBits);
        }
        if(hasJordan) {
            // J commutes with D, so ad(J) preserves each eigenvalue-difference
            // subspace and commutes with the masked inverse of n-ad(D).
            // If J^l=0, ad(J)^(2*l-1)=0 and the inverse series terminates.
            acb_mat_set(correction.value,coefficient.value);
            for(std::size_t k=1;k<2*endpointData.jordanIndex-1;++k) {
                context.tick(2*square*static_cast<std::size_t>(order));
                acb_mat_mul(product.value,jordan.value,correction.value,workingBits);
                acb_mat_mul(buffer.value,correction.value,jordan.value,workingBits);
                acb_mat_sub(product.value,product.value,buffer.value,workingBits);
                for(slong row=0;row<order;++row)for(slong column=0;column<order;++column)
                    acb_mul(acb_mat_entry(correction.value,row,column),acb_mat_entry(product.value,row,column),
                            acb_mat_entry(inverseDivisors.value,row,column),workingBits);
                acb_mat_add(coefficient.value,coefficient.value,correction.value,workingBits);
            }
        }
        if(hasResonance) {
            acb_mat_bound_inf_norm(norm.value,resonances.back().matrix.value);
            mag_mul_2exp_si(norm.value,norm.value,n);
            mag_add(coupling.value,coupling.value,norm.value);
            if(!enlargeSeed())return "resonance_coupling_limit";
        }
        if(endpointData.logarithmic) {
            history.emplace_back(order);
            acb_mat_set(history.back().value,coefficient.value);
            if(history.size()>static_cast<std::size_t>(endpointData.maxRealDifference))history.pop_front();
        }
        acb_mat_add(total.value,total.value,coefficient.value,workingBits);
        if(n<=seedOrder) {
            acb_mat_bound_inf_norm(norm.value,coefficient.value);
            mag_mul_2exp_si(norm.value,norm.value,n);
            mag_max(majorant.value,majorant.value,norm.value);
        }
        if(!acb_mat_is_finite(total.value))return "inconclusive";
        if(n>=seedOrder) {
            mag_mul_2exp_si(tail.value,majorant.value,-n);
            if(mag_cmp_2exp_si(tail.value,target)<=0) {
                acb_mat_add_error_mag(total.value,tail.value);
                seriesOrder=n;
                break;
            }
        }
    }
    if(!seriesOrder)return "frobenius_series_limit";
    ComplexBall logValue,power;
    logarithmAtAnchor(logValue.value,displacement,cutSide,workingBits);
    acb_mat_mul(frame.value,basis.value,total.value,workingBits);
    for(slong column=0;column<order;++column) {
        fuchsian_transport::toBall(power.value,endpointData.exponents[static_cast<std::size_t>(column)],workingBits);
        acb_mul(power.value,power.value,logValue.value,workingBits);
        acb_exp(power.value,power.value,workingBits);
        for(slong row=0;row<order;++row) {
            auto entry=acb_mat_entry(frame.value,row,column);
            acb_mul(entry,entry,power.value,workingBits);
        }
    }
    if(hasJordan||!resonances.empty()) {
        // In the intrinsic coordinate u=z-s, N=J+sum R_m eta^(-m).
        // A nonzero entry either increases the real exponent or, within
        // an equal exponent, decreases the basis index. Hence N^order=0.
        Matrix logarithm(order),exponential(order),term(order);
        if(hasJordan)acb_mat_set(logarithm.value,jordan.value);
        for(const auto& resonance:resonances) {
            acb_pow_si(power.value,displacementBall.value,-resonance.index,workingBits);
            acb_mat_scalar_mul_acb(buffer.value,resonance.matrix.value,power.value,workingBits);
            acb_mat_add(logarithm.value,logarithm.value,buffer.value,workingBits);
        }
        acb_mat_scalar_mul_acb(logarithm.value,logarithm.value,logValue.value,workingBits);
        acb_mat_one(exponential.value);
        acb_mat_one(term.value);
        for(slong k=1;k<order;++k) {
            acb_mat_mul(buffer.value,term.value,logarithm.value,workingBits);
            acb_mat_scalar_div_si(term.value,buffer.value,k,workingBits);
            acb_mat_add(exponential.value,exponential.value,term.value,workingBits);
        }
        acb_mat_mul(buffer.value,frame.value,exponential.value,workingBits);
        acb_mat_swap(frame.value,buffer.value);
    }
    return acb_mat_is_finite(frame.value)?std::string{}:"inconclusive";
}

Json enclose(ScalarContext& context,const Json& request) {
    const auto order=request.value("matrix_order",0L);
    const auto bits=request.value("bits",128L);
    const auto pathCount=request.value("vertex_count",std::size_t{});
    const auto& pathEntries=request.at("entries");
    const auto& poleEntries=request.at("poles");
    const auto poleCount=poleEntries.size()/2;
    const auto leftIndex=request.value("left_index",1L),rightIndex=request.value("right_index",static_cast<long>(poleCount));
    const auto leftSide=request.value("left_cut_side",1L),rightSide=request.value("right_cut_side",1L);
    if(order<1||order>8||bits<32||bits>512||pathCount<2||pathCount>257||
       !pathEntries.is_array()||pathEntries.size()!=2*pathCount||
       !poleEntries.is_array()||poleEntries.size()!=2*poleCount||poleCount<2||poleCount>16||
       leftIndex<1||static_cast<std::size_t>(leftIndex)>poleCount||
       rightIndex<1||static_cast<std::size_t>(rightIndex)>poleCount||leftIndex==rightIndex||
       (leftSide!=-1&&leftSide!=1)||(rightSide!=-1&&rightSide!=1)||context.approximate()||context.complex())
        throw Error(1,"Use two distinct declared singular endpoints, exact matching anchors, order 1 to 8, and 32 to 512 bits.");
    const auto square=static_cast<std::size_t>(order*order);
    const auto left=static_cast<std::size_t>(leftIndex-1),right=static_cast<std::size_t>(rightIndex-1);
    std::vector<Point> poles;
    for(std::size_t i=0;i<poleCount;++i) {
        auto pole=fuchsian_transport::readPoint(context,poleEntries,2*i);
        if(std::ranges::any_of(poles,[&](const Point& other){return fuchsian_transport::equal(pole,other);}))
            throw Error(1,"Pole locations must be distinct.");
        poles.push_back(std::move(pole));
    }
    const auto residues=readComplexEntries(context,request.at("residues"),
        request.value("imaginary_residues",Json::array()),square*poleCount);
    const auto leftData=readEndpointData(context,request,"left",static_cast<std::size_t>(order),residues.data()+left*square,residues);
    const auto rightData=readEndpointData(context,request,"right",static_cast<std::size_t>(order),residues.data()+right*square,residues);
    const auto start=fuchsian_transport::readPoint(context,pathEntries,0);
    const auto finish=fuchsian_transport::readPoint(context,pathEntries,2*(pathCount-1));
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Use closed exact rational data without unresolved conditions.");

    const auto workingBits=bits+32;
    auto result=base("rigorous_enclosure","partial");
    result.update({{"coefficient_domain","complex_rectangular_enclosure"},{"path_kind","singular_connection"},
                   {"method","Certified Frobenius endpoint series and path-ordered ACB Taylor transport"},
                   {"matrix_order",order},{"pole_count",poleCount},{"edge_count",pathCount-1},
                   {"left_index",leftIndex},{"right_index",rightIndex},{"left_cut_side",leftSide},{"right_cut_side",rightSide},
                   {"working_precision_bits",workingBits},{"requested_tail_bits",bits},
                   {"left_commuting_resonance",leftData.commutingResonance?1:0},
                   {"right_commuting_resonance",rightData.commutingResonance?1:0},
                   {"left_logarithmic_normal_form",leftData.logarithmic||leftData.jordanIndex>1?1:0},
                   {"right_logarithmic_normal_form",rightData.logarithmic||rightData.jordanIndex>1?1:0},
                   {"left_jordan_index",leftData.jordanIndex},{"right_jordan_index",rightData.jordanIndex}});
    const auto unresolved=[&](std::string_view outcome,std::string diagnostic) {
        result["outcome"]=outcome;
        result["diagnostic"]=std::move(diagnostic);
        result["evidence"]="unchecked";
        return result;
    };
    Matrix leftFrame(order),rightFrame(order),transport(order),product(order),connection(order);
    slong leftSeries=0,rightSeries=0;
    auto failure=endpointFrame(context,leftFrame,leftSeries,start,left,poles,residues,leftData,
                               static_cast<int>(leftSide),bits,workingBits);
    if(!failure.empty())
        return unresolved(failure,"Could not certify the left endpoint Frobenius frame. Check its basis and matching anchor.");
    result["left_series_order"]=leftSeries;
    failure=endpointFrame(context,rightFrame,rightSeries,finish,right,poles,residues,rightData,
                          static_cast<int>(rightSide),bits,workingBits);
    if(!failure.empty())
        return unresolved(failure,"Could not certify the right endpoint Frobenius frame. Check its basis and matching anchor.");
    result["right_series_order"]=rightSeries;
    const auto continued=fuchsian_transport::enclose(context,request,&transport);
    for(const auto* key:{"step_count","taylor_order","bad_edge","bad_pole"})if(continued.contains(key))result[key]=continued.at(key);
    if(continued.at("outcome")!="enclosed")
        return unresolved(continued.at("outcome").get<std::string>(),continued.at("diagnostic").get<std::string>());
    if(!acb_mat_inv(product.value,rightFrame.value,workingBits))
        return unresolved("inconclusive","Could not certify the inverse of the right endpoint frame.");
    acb_mat_mul(connection.value,transport.value,leftFrame.value,workingBits);
    acb_mat_mul(transport.value,product.value,connection.value,workingBits);
    if(!acb_mat_is_finite(transport.value))return unresolved("inconclusive","The composed connection enclosure is not finite.");
    fuchsian_transport::writeMatrixBounds(context,result,transport,workingBits);
    result.update({{"execution","completed"},{"coverage","complete_for_declared_scope"},
                   {"verification","interval_certified"},{"evidence","interval_certified"},{"outcome","enclosed"},
                   {"conditions",Json::array()},
                   {"text","Certified connection between pole-normalized Frobenius frames."}});
    return result;
}
} // namespace fuchsian_singular_connection