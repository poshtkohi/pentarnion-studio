// Shared summaries and random streams are supplied by the bounded Bayesian engine.
std::optional<double> gradientDensity(const MetropolisRequest& request,MetropolisResult& out,
                                      std::span<const double> point,std::span<double> gradient) {
    if(!inside(request,point)) {
        ++out.outsideSupport;
        return {};
    }
    ++out.evaluations;
    const auto value=request.logDensityGradient(point,gradient);
    if(!value)++out.outsideSupport;
    else if(!std::isfinite(*value)||!allFinite(gradient))
        throw Error(ErrorKind::Arithmetic,"The Hamiltonian target and gradient must be finite inside support.");
    if(value)++out.gradientEvaluations;
    return value;
}

long double kinetic(std::span<const double> momentum,std::span<const double> mass) {
    long double energy=0;
    for(std::size_t i=0;i<momentum.size();++i) {
        const auto scaled=static_cast<long double>(momentum[i])/std::sqrt(mass[i]);
        energy+=scaled*scaled/2;
    }
    return energy;
}

void drawHamiltonianChain(const MetropolisRequest& r,MetropolisResult& out,Budget& budget,std::size_t chain) {
    const auto d=r.dimension;
    const auto start=r.starts.subspan(chain*d,d);
    std::vector<double> point(start.begin(),start.end()),proposal(d),gradient(d),nextGradient(d),momentum(d);
    std::vector<double> predictiveInput(d+r.predictiveNormals);
    std::mt19937_64 rng(noise::mix(r.seed^static_cast<std::uint64_t>(chain)));
    std::mt19937_64 predictiveRng(noise::mix(r.seed^UINT64_C(0x988dbc7a226f0ab5)^static_cast<std::uint64_t>(chain)));
    budget.tick(d);
    auto current=gradientDensity(r,out,point,gradient);
    if(!current)throw Error(ErrorKind::Input,"Every Hamiltonian chain must start inside its target support.");

    double logMultiplier=0;
    std::size_t acceptedWarmup=0,acceptedRetained=0,divergedWarmup=0,divergedRetained=0;
    for(std::size_t i=0;i<r.warmup+r.draws*r.thin;++i) {
        budget.tick(12+d*8);
        auto step=r.hmcStepSize*std::exp(logMultiplier);
        // Randomize trajectory length independently of the state to avoid exact periodic proposals.
        const auto leapfrogs=1+static_cast<std::size_t>(rng()%r.hmcLeapfrogSteps);
        for(std::size_t j=0;j<d;++j)momentum[j]=std::sqrt(r.hmcMass[j])*noise::normal(rng);
        const auto initialEnergy=kinetic(momentum,r.hmcMass);
        std::copy(point.begin(),point.end(),proposal.begin());
        for(std::size_t j=0;j<d;++j)momentum[j]+=.5*step*gradient[j];
        std::optional<double> proposed;
        bool finiteTrajectory=std::isfinite(initialEnergy);
        for(std::size_t k=0;k<leapfrogs&&finiteTrajectory;++k) {
            budget.tick(12+d*8);
            for(std::size_t j=0;j<d;++j)proposal[j]+=step*(momentum[j]/r.hmcMass[j]);
            if(!allFinite(proposal)) {finiteTrajectory=false;break;}
            proposed=gradientDensity(r,out,proposal,nextGradient);
            if(!proposed)break;
            const auto kick=k+1==leapfrogs?.5*step:step;
            for(std::size_t j=0;j<d;++j)momentum[j]+=kick*nextGradient[j];
            finiteTrajectory=allFinite(momentum);
        }
        long double ratio=-std::numeric_limits<long double>::infinity();
        if(finiteTrajectory&&proposed)
            ratio=static_cast<long double>(*proposed)-*current+initialEnergy-kinetic(momentum,r.hmcMass);
        const bool diverged=!finiteTrajectory||(proposed&&(!std::isfinite(ratio)||std::abs(ratio)>1000));
        // The cutoff uses absolute energy error, so a large-error reverse path is rejected too.
        const auto logUniform=std::log(noise::uniform(rng));
        const bool accepted=!diverged&&proposed&&logUniform<std::min(0.L,ratio);
        if(accepted) {
            point.swap(proposal);
            gradient.swap(nextGradient);
            current=proposed;
        }
        if(i<r.warmup) {
            acceptedWarmup+=accepted;
            divergedWarmup+=diverged;
            if(r.adapt) {
                const auto gain=std::min(.12,1/std::sqrt(25+static_cast<double>(i)));
                const auto probability=!diverged&&proposed?std::exp(std::min(0.L,ratio)):0.L;
                logMultiplier=std::clamp(logMultiplier+gain*(static_cast<double>(probability)-r.hmcTargetAcceptance),-6.,6.);
            }
            continue;
        }
        acceptedRetained+=accepted;
        divergedRetained+=diverged;
        if((i-r.warmup+1)%r.thin)continue;
        out.samples.insert(out.samples.end(),point.begin(),point.end());
        out.logDensity.push_back(*current);
        out.chain.push_back(static_cast<double>(chain+1));
        if(r.predict) {
            budget.tick(r.predictionSize+8*r.predictiveNormals);
            std::copy(point.begin(),point.end(),predictiveInput.begin());
            for(std::size_t j=d;j<predictiveInput.size();++j)predictiveInput[j]=noise::normal(predictiveRng);
            const auto first=out.predictiveSamples.size();
            out.predictiveSamples.resize(first+r.predictionSize);
            auto output=std::span<double>(out.predictiveSamples).subspan(first,r.predictionSize);
            r.predict(predictiveInput,output);
            if(!allFinite(output))throw Error(ErrorKind::Arithmetic,"The native prediction returned nonfinite data.");
        }
    }
    out.warmupAcceptance.push_back(r.warmup?static_cast<double>(acceptedWarmup)/r.warmup:0);
    out.acceptance.push_back(static_cast<double>(acceptedRetained)/(r.draws*r.thin));
    out.proposalMultiplier.push_back(std::exp(logMultiplier));
    out.hmcStepSize.push_back(r.hmcStepSize*std::exp(logMultiplier));
    out.hmcDivergences.push_back(static_cast<double>(divergedRetained));
    out.hmcWarmupDivergences.push_back(static_cast<double>(divergedWarmup));
}
