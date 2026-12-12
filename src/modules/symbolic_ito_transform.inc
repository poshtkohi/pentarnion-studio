Json itoCoordinateTransform(Ring& ring,const Json& request) {
    const auto n=request.at("source_state_count").get<std::size_t>();
    const auto m=request.at("noise_count").get<std::size_t>();
    constexpr std::size_t maximum=5;
    if(!n||n>maximum||n>ring.ids.size()||!m||m>maximum||
       ring.context.complex()||ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Itô transformation needs unguarded exact real polynomials, 1..5 states and 1..5 noise channels.");
    const auto drift=ring.polynomials(request.at("entries"),maximum);
    const auto diffusion=ring.polynomials(request.at("diffusion"),maximum*maximum);
    const auto map=ring.polynomials(request.at("map"),maximum);
    const auto p=map.size();
    if(drift.size()!=n||diffusion.size()!=n*m||!p||ring.context.complex()||
       ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Supply an exact polynomial drift column, matching diffusion rows and 1..5 coordinate map expressions.");

    const auto gram=[&](const std::vector<Polynomial>& factors,std::size_t rows) {
        std::vector<Polynomial> covariance(rows*rows,ring.zero());
        for(std::size_t i=0;i<rows;++i)
            for(std::size_t j=0;j<rows;++j)
                for(std::size_t k=0;k<m;++k)
                    ring.addScaled(covariance[i*rows+j],ring.multiply(factors[i*m+k],factors[j*m+k]),{},1);
        return covariance;
    };
    const auto sourceCovariance=gram(diffusion,n);
    std::vector<Polynomial> jacobian;
    jacobian.reserve(p*n);
    for(const auto& expression:map)
        for(std::size_t j=0;j<n;++j)
            jacobian.push_back(ring.derivative(expression,j));

    std::vector<Polynomial> mappedDrift(p,ring.zero()),itoCorrection(p,ring.zero());
    std::vector<Polynomial> mappedDiffusion(p*m,ring.zero());
    for(std::size_t i=0;i<p;++i) {
        for(std::size_t j=0;j<n;++j) {
            const auto& gradient=jacobian[i*n+j];
            ring.addScaled(mappedDrift[i],ring.multiply(gradient,drift[j]),{},1);
            for(std::size_t k=0;k<m;++k)
                ring.addScaled(mappedDiffusion[i*m+k],ring.multiply(gradient,diffusion[j*m+k]),{},1);
            for(std::size_t k=0;k<n;++k) {
                const auto hessian=ring.derivative(gradient,k);
                ring.addScaled(itoCorrection[i],ring.multiply(hessian,sourceCovariance[j*n+k]),{},Rational(1)/2);
            }
        }
        ring.addScaled(mappedDrift[i],itoCorrection[i],{},1);
    }

    // First form the mapped Gram matrix from J*B. Independently verify it
    // from J*(B*B^T)*J^T to catch indexing and channel-contraction errors.
    const auto covariance=gram(mappedDiffusion,p);
    for(std::size_t i=0;i<p;++i) {
        for(std::size_t j=0;j<p;++j) {
            auto direct=ring.zero();
            for(std::size_t k=0;k<n;++k)
                for(std::size_t l=0;l<n;++l) {
                    const auto left=ring.multiply(jacobian[i*n+k],sourceCovariance[k*n+l]);
                    ring.addScaled(direct,ring.multiply(left,jacobian[j*n+l]),{},1);
                }
            if(direct!=covariance[i*p+j])
                throw Error(4,"The exact transformed covariance failed the direct Jacobian transport check.");
        }
    }

    const auto matrix=[&](const std::vector<Polynomial>& values,std::size_t rows,std::size_t columns) {
        return Json{{"entries",ring.sources(values)},{"rows",rows},{"columns",columns}};
    };
    auto report=result(ring,mappedDrift,"exact_ito_chain_rule_checked","independent_brownian_polynomial_coefficients");
    report["rows"]=p;
    report["columns"]=1;
    report["matrices"]={{"drift",matrix(mappedDrift,p,1)},{"diffusion",matrix(mappedDiffusion,p,m)},
        {"covariance",matrix(covariance,p,p)},{"source_covariance",matrix(sourceCovariance,n,n)},
        {"jacobian",matrix(jacobian,p,n)},{"ito_correction",matrix(itoCorrection,p,1)}};
    report["source_state_count"]=n;
    report["target_state_count"]=p;
    report["noise_count"]=m;
    report["interpretation"]="ito_independent_standard_brownian";
    report["coefficient_coordinates"]="source_state";
    report["evidence"]="exact_polynomial_covariance_transport_checked";
    return report;
}
