// Numerical seed generation is followed by the same validated exact-box predicate as the cover.
using ApproximateOrbit=std::array<double,maxSpatialStates>;
using ApproximateNewtonSystem=std::array<std::array<double,maxSpatialStates+1>,maxSpatialStates>;

double approximateRational(const Rational& value,slong bits) {
    Ball ball;
    arb_set_fmpq(ball.value,value.value,bits);
    return arf_get_d(arb_midref(ball.value),ARF_RND_NEAR);
}

bool approximateReturn(const Field& field,const Section& section,const ApproximateOrbit& variables,
                       std::size_t dimension,std::size_t pieces,ApproximateOrbit& residual) {
    const auto duration=variables[dimension-1];
    if(!(duration>0)||!std::isfinite(duration))return false;
    Balls coordinates(dimension-1);
    for(std::size_t i=0;i+1<dimension;++i) {
        if(!std::isfinite(variables[i]))return false;
        arb_set_d(coordinates[i].value,variables[i]);
    }
    auto start=section.node(coordinates,0);
    auto finish=copyBalls(start);
    if(!field.guess(finish,duration,pieces))return false;
    for(std::size_t i=0;i<dimension;++i) {
        residual[i]=arf_get_d(arb_midref(finish[i].value),ARF_RND_NEAR)-
                    arf_get_d(arb_midref(start[i].value),ARF_RND_NEAR);
        if(!std::isfinite(residual[i]))return false;
    }
    return true;
}

double maxResidual(const ApproximateOrbit& residual,std::size_t dimension) {
    double error=0;
    for(std::size_t i=0;i<dimension;++i)error=std::max(error,std::abs(residual[i]));
    return error;
}

bool approximateNewtonStep(ApproximateNewtonSystem& table,std::size_t n,ApproximateOrbit& step) {
    for(std::size_t column=0;column<n;++column) {
        auto pivot=column;
        for(std::size_t row=column+1;row<n;++row)
            if(std::abs(table[row][column])>std::abs(table[pivot][column]))pivot=row;
        const auto diagonal=table[pivot][column];
        if(!std::isfinite(diagonal)||std::abs(diagonal)<1e-12)return false;
        std::swap(table[column],table[pivot]);
        for(std::size_t row=column+1;row<n;++row) {
            const auto factor=table[row][column]/diagonal;
            for(std::size_t j=column+1;j<=n;++j)table[row][j]-=factor*table[column][j];
        }
    }
    for(auto row=n;row>0;--row) {
        auto value=table[row-1][n];
        for(std::size_t column=row;column<n;++column)value-=table[row-1][column]*step[column];
        step[row-1]=value/table[row-1][row-1];
        if(!std::isfinite(step[row-1]))return false;
    }
    return true;
}

std::optional<ApproximateOrbit> refineProbe(const Field& field,const Section& section,const Box& box,
                                           std::size_t probe,std::size_t rkPieces,
                                           const ApproximateOrbit* proposed=nullptr) {
    const auto n=box.size();
    Box free(box.begin(),box.end()-1);
    const auto axis=splitCoordinate(free);
    ApproximateOrbit candidate{},residual{};
    for(std::size_t i=0;i<n;++i) {
        const auto lo=approximateRational(box[i].lower,section.bits),hi=approximateRational(box[i].upper,section.bits);
        if(!std::isfinite(lo)||!std::isfinite(hi))return {};
        candidate[i]=proposed?(*proposed)[i]:std::lerp(lo,hi,i==axis?(probe%2==0?.1:.9):.5);
    }
    if(!approximateReturn(field,section,candidate,n,rkPieces,residual))return {};
    for(std::size_t iteration=0;iteration<9;++iteration) {
        const auto before=maxResidual(residual,n);
        if(before<1e-10)return candidate;
        ApproximateNewtonSystem system{};
        for(std::size_t column=0;column<n;++column) {
            auto changed=candidate;
            changed[column]+=std::ldexp(std::max(1.,std::abs(candidate[column])),-18);
            const auto step=changed[column]-candidate[column];
            ApproximateOrbit perturbed{};
            if(!approximateReturn(field,section,changed,n,rkPieces,perturbed))return {};
            for(std::size_t row=0;row<n;++row)system[row][column]=(perturbed[row]-residual[row])/step;
            system[column][n]=-residual[column];
        }
        ApproximateOrbit step{};
        if(!approximateNewtonStep(system,n,step))return {};
        bool improved=false;
        for(const double damping:{1.,.5,.25,.125}) {
            auto trial=candidate;
            for(std::size_t i=0;i<n;++i)trial[i]+=damping*step[i];
            ApproximateOrbit next{};
            if(!approximateReturn(field,section,trial,n,rkPieces,next)||maxResidual(next,n)>=before)continue;
            candidate=trial;
            residual=next;
            improved=true;
            break;
        }
        if(!improved)break;
    }
    if(maxResidual(residual,n)<1e-8)return candidate;
    return {};
}

std::optional<Box> certifyProbeBox(const ApproximateOrbit& estimate,const Box& region,const Rational& radius) {
    Box seed(region.size());
    for(std::size_t i=0;i<seed.size();++i) {
        Endpoint center;
        arf_set_d(center.value,estimate[i]);
        Rational exact;
        arf_get_fmpq(exact.value,center.value);
        if(fmpq_cmp(exact.value,region[i].lower.value)<=0||fmpq_cmp(exact.value,region[i].upper.value)>=0)
            return {};
        fmpq_sub(seed[i].lower.value,exact.value,radius.value);
        fmpq_add(seed[i].upper.value,exact.value,radius.value);
        if(fmpq_cmp(seed[i].lower.value,region[i].lower.value)<0)
            fmpq_set(seed[i].lower.value,region[i].lower.value);
        if(fmpq_cmp(seed[i].upper.value,region[i].upper.value)>0)
            fmpq_set(seed[i].upper.value,region[i].upper.value);
    }
    return seed;
}

bool sameSection(const Witness& source,const Witness& target,slong bits) {
    if(source.section!=target.section||
       !within(source.root.enclosure.back().value,target.root.domain.back(),bits))return false;
    for(std::size_t i=0;i+1<target.root.domain.size();++i)
        if(!within(source.root.enclosure[i].value,target.root.domain[i],bits))return false;
    return true;
}
