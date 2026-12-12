// Included after the exact one-parameter semidefinite solver.
namespace quartic_sos {

Json solve(Ring& ring,const Json& request) {
    const auto entries=ring.polynomials(request.at("entries"),1);
    if(ring.ids.size()!=1||entries.size()!=1||ring.context.complex()||ring.context.approximate()||
       !ring.context.conditions().empty()||(!entries.front().empty()&&degree(entries.front().rbegin()->first)>4))
        throw Error(1,"Quartic SOS classification requires an exact real rational polynomial of degree at most four.");

    std::array<Rational,5> coefficients{};
    for(const auto& [monomial,coefficient]:entries.front())coefficients[monomial[0]]=coefficient;
    Ring pencil(ring.context,{{"variables",{"penta_quartic_gram_parameter"}}});
    Monomial parameter{};
    parameter[0]=1;
    auto s=pencil.zero();
    pencil.addTerm(s,parameter,1);
    auto center=pencil.constant(coefficients[2]);
    pencil.addScaled(center,s,{},-2);
    const auto linear=pencil.constant(coefficients[1]/2),cubic=pencil.constant(coefficients[3]/2);
    ParameterTable gram{
        {pencil.constant(coefficients[0]),linear,s},
        {linear,center,cubic},
        {s,cubic,pencil.constant(coefficients[4])}
    };
    auto source=Json::array();
    for(const auto& row:gram)for(const auto& element:row)source.push_back(pencil.source(element));
    auto proof=affine_sdp_line::solve(pencil,{{"rows",3},{"columns",3},{"entries",std::move(source)},
        {"objective","0"},{"bits",request.value("bits",32L)}});

    const bool feasible=proof.at("feasible")==1;
    auto report=status("algebraic_certificate_verified","univariate_real_polynomials_degree_at_most_four");
    report["coverage_complete"]=1;
    report["rational_gram"]=0;
    report["sos_status"]=feasible?"verified_sos":"not_nonnegative";
    report["gram_feasible_kind"]=proof.at("feasible_kind");
    report["gram_pencil_certificate"]=std::move(proof);
    if(!feasible)return report;

    // A rational point in any open feasible cell supplies a rational Gram.
    // Try two natural candidates as well, to resolve common singleton cases.
    std::vector<Rational> candidates{0,coefficients[2]/2};
    for(const auto& cell:report.at("gram_pencil_certificate").at("sign_cells"))
        if(cell.at("kind")=="open_interval"&&cell.at("feasible")==true) {
            candidates.emplace_back(cell.at("sample").get<std::string>());
            break;
        }
    for(const auto& candidate:candidates) {
        ParameterTable exact(3,std::vector<Polynomial>(3,ring.zero()));
        for(std::size_t i=0;i<3;++i)for(std::size_t j=0;j<3;++j)
            exact[i][j]=ring.constant(atPoint(pencil,gram[i][j],candidate));
        bool nonnegative=true;
        for(std::size_t order=1;order<=3&&nonnegative;++order)
            for(const auto& indices:matrixSubsets(3,order))
                if(constantCoefficient(parameterMinor(ring,exact,indices,indices))<0) {
                    nonnegative=false;
                    break;
                }
        if(!nonnegative)continue;
        auto reconstructed=ring.zero();
        auto matrix=Json::array();
        for(std::size_t i=0;i<3;++i)for(std::size_t j=0;j<3;++j) {
            const auto scalar=constantCoefficient(exact[i][j]);
            Monomial power{};
            power[0]=static_cast<std::uint8_t>(i+j);
            ring.addTerm(reconstructed,power,scalar);
            matrix.push_back(scalar.str());
        }
        if(reconstructed!=entries.front())
            throw Error(4,"The rational Gram matrix does not reproduce the quartic.");
        report["rational_gram"]=1;
        report["gram_parameter"]=candidate.str();
        report["entries"]=std::move(matrix);
        report["rows"]=3;
        report["columns"]=3;
        return report;
    }
    return report;
}

} // namespace quartic_sos
