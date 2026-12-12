void hamiltonianBayesTests() {
    using namespace penta::inference::bayes;
    const std::array<double,6> starts{-1,-1,0,0,1,1};
    const std::array<double,2> mass{1,.7};
    MetropolisRequest request;
    request.starts=starts;
    request.chains=3;
    request.dimension=2;
    request.draws=2200;
    request.warmup=350;
    request.seed=5371;
    request.hmcMass=mass;
    request.hmcStepSize=.13;
    request.logDensityGradient=[](auto point,auto gradient) {
        const auto x=point[0],delta=point[1]-.7*x;
        gradient[0]=-x-.5*x*x*x+3.5*delta;
        gradient[1]=-5*delta;
        return -.5*x*x-.125*x*x*x*x-delta*delta/.4;
    };
    const auto quartic=metropolis(request),replayed=metropolis(request);
    const auto variance=quadratureVariance();
    check(quartic.samples==replayed.samples&&quartic.hmcStepSize==replayed.hmcStepSize,
          "HMC warmup, trajectory lengths or retained draws were not deterministic.");
    check(std::abs(quartic.mean[0])<.08&&std::abs(quartic.covariance[0]-variance)<.085&&
          std::abs(quartic.covariance[1]-.7*variance)<.085&&quartic.rhat[0]<1.08&&
          quartic.bulkEss[0]>100&&quartic.hmcStepSize.size()==3,
          "Seeded HMC disagrees with the independently integrated correlated target.");
    request.hmcStepSize=100;
    request.hmcLeapfrogSteps=3;
    request.warmup=0;
    request.draws=16;
    request.adapt=false;
    const auto divergent=metropolis(request);
    check(divergent.hmcDivergences[0]==16&&divergent.acceptance[0]==0,
          "Large Hamiltonian errors must be diagnosed and rejected.");

    const std::array<double,4> data{-.7,.4,1.2,.1};
    const std::array<std::size_t,4> groups{0,0,1,1};
    const std::array<double,8> design{1,-1,1,0,1,1,1,2};
    std::array<double,16> correlation{1,.25,0,0,.25,1,0,0,0,0,1,.25,0,0,.25,1};
    const std::array<double,4> location{0,0,-1,0},scale{2,.8,.75,.6};
    const GaussianHierarchicalScoreRequest model{data,design,correlation,location,scale,groups,2,2,{}};
    const auto score=gaussianHierarchicalScore(model);
    const std::array<double,6> point{.2,-.3,-.4,.08,-.5,.6};
    std::array<double,6> derivative{},unused{};
    const auto evaluated=score(point,derivative);
    check(bool(evaluated),"Valid correlated heteroscedastic model has no posterior score.");
    constexpr double step=1e-6;
    for(std::size_t j=0;j<point.size();++j) {
        auto left=point,right=point;
        left[j]-=step;right[j]+=step;
        const auto finiteDifference=(*score(right,unused)-*score(left,unused))/(2*step);
        check(std::abs(finiteDifference-derivative[j])<2e-6,
              "The hierarchical analytic derivative disagrees with independent finite differences.");
    }
    constexpr double rho=.25;
    const auto tau=std::exp(point[1]);
    std::array<double,4> residual{};
    auto reference=-5*std::log(2*std::acos(-1.0))-std::log(1-rho*rho);
    for(std::size_t i=0;i<data.size();++i) {
        const auto logSigma=point[2]+design[2*i+1]*point[3];
        reference-=logSigma;
        residual[i]=(data[i]-point[0]-tau*point[4+groups[i]])*std::exp(-logSigma);
    }
    for(std::size_t i:{0u,2u})
        reference-=(residual[i]*residual[i]+residual[i+1]*residual[i+1]-2*rho*residual[i]*residual[i+1])/
            (2*(1-rho*rho));
    for(std::size_t j=0;j<point.size();++j) {
        const auto sigma=j<4?scale[j]:1.;
        const auto centre=j<4?location[j]:0.;
        const auto ratio=(point[j]-centre)/sigma;
        reference-=.5*ratio*ratio+std::log(sigma);
    }
    check(std::abs(reference-*evaluated)<1e-12,
          "The correlated likelihood lost its scale Jacobian, determinant or Gaussian prior normalization.");
    const std::array<double,18> hierarchicalStarts{-.2,-.3,-.6,0,-.5,.5,
        0,0,-.5,.06,-.6,.6,.2,-.1,-.4,-.04,-.4,.7};
    const std::array<double,6> hierarchyMass{1,1,1,1,1,1};
    request.starts=hierarchicalStarts;
    request.dimension=6;
    request.hmcMass=hierarchyMass;
    request.logDensityGradient=score;
    request.hmcStepSize=.05;
    request.hmcLeapfrogSteps=14;
    request.warmup=300;
    request.draws=1000;
    request.adapt=true;
    const auto hierarchical=metropolis(request);
    check(hierarchical.samples.size()==18'000&&hierarchical.gradientEvaluations>3000&&
          hierarchical.rhat[0]<1.15&&hierarchical.bulkEss[0]>50&&std::abs(hierarchical.mean[0])<1.,
          "Sampling the correlated hierarchical target did not reproduce its bounded benchmark.");
    correlation[1]=correlation[4]=1.;
    bool improper=false;
    try {(void)gaussianHierarchicalScore(model);}
    catch(const Error& error){improper=error.kind==ErrorKind::Input;}
    check(improper,"A singular residual correlation was accepted.");
}
