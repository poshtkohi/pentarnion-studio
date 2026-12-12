// The singular elimination is necessary even for a rank change at an isolated
// time. A graph that constrains the determinant to zero is only a sufficient
// construction until the reverse inclusion covers the entire candidate locus.
struct SingularLeaf {
    std::vector<Polynomial> equations;
    std::string_view method;
};

struct SingularCover {
    bool complete=false;
    std::vector<SingularLeaf> leaves;
    Json proof=Json::object();
};

std::optional<Json> extendRegularJet(Ring& base,const differential_decomposition::Prime& regular,
                                      const Polynomial& delta,const std::vector<Polynomial>& numerators,
                                      const std::vector<Polynomial>& horizontalField,
                                      const Groebner& candidate,Texts& text) {
    if(!differential_decomposition::included(base,regular.equations,candidate))return {};
    const auto primeBasis=groebner(base,regular.equations);
    if(base.divide(delta,primeBasis.generators).remainder.empty())return {};

    auto generators=regular.equations;
    generators.push_back(delta);
    const auto divisionBasis=groebner(base,generators);
    auto field=horizontalField;
    auto cancellations=Json::array(),tangencies=Json::array();
    const auto n=numerators.size();
    for(std::size_t i=0;i<n;++i) {
        const auto divided=base.divide(numerators[i],divisionBasis.generators);
        if(!divided.remainder.empty())return {};
        std::vector<Polynomial> identity(generators.size(),base.zero());
        for(std::size_t row=0;row<divisionBasis.generators.size();++row)
            for(std::size_t column=0;column<generators.size();++column)
                base.addScaled(identity[column],base.multiply(divided.quotients[row],
                    divisionBasis.certificates[row][column]),{},1);
        verifyCombination(base,numerators[i],base.zero(),generators,identity);
        field[n+i]=identity.back();
        checkJetBudget(field[n+i]);
        cancellations.push_back(text.list(base,identity));
    }
    for(const auto& equation:regular.equations) {
        const auto derivative=lieDerivative(base,equation,field);
        checkJetBudget(derivative);
        const auto divided=base.divide(derivative,primeBasis.generators);
        if(!divided.remainder.empty())return {};
        verifyCombination(base,derivative,base.zero(),primeBasis.generators,divided.quotients);
        tangencies.push_back({{"derivative",text.encode(base,derivative)},
                              {"membership",text.list(base,divided.quotients)}});
    }
    const auto deltaDerivative=lieDerivative(base,delta,field);
    const auto crossing=base.divide(deltaDerivative,candidate.generators);
    verifyCombination(base,deltaDerivative,crossing.remainder,candidate.generators,crossing.quotients);
    return Json{{"proof","polynomial_regular_branch_extension"},{"regular_prime",text.list(base,regular.equations)},
        {"cancellation_generators",text.list(base,generators)},{"numerator_membership",std::move(cancellations)},
        {"extended_accelerations",text.list(base,std::vector<Polynomial>(field.begin()+static_cast<std::ptrdiff_t>(n),
                                            field.begin()+static_cast<std::ptrdiff_t>(2*n)))},
        {"tangency_basis",text.list(base,primeBasis.generators)},{"tangency_membership",std::move(tangencies)},
        {"determinant_derivative",text.encode(base,deltaDerivative)},
        {"determinant_derivative_remainder",text.encode(base,crossing.remainder)},
        {"transverse_at_every_candidate_jet",!crossing.remainder.empty()&&constantPolynomial(crossing.remainder)}};
}

SingularCover coverSingularJets(Ring& base,const Singular& consistency,
                                const std::vector<differential_decomposition::Prime>& regular,
                                const Polynomial& delta,const Polynomial& guard,
                                const std::vector<Polynomial>& numerators,
                                const std::vector<Polynomial>& horizontalField,bool clocked,Texts& text) {
    SingularCover result;
    if(consistency.projected.empty())return result;
    ScalarContext ordinaryContext(false,[&](std::size_t work){base.context.tick(work);});
    Ring ordinaryRing(ordinaryContext,{{"variables",base.ids},{"order","lex"}});
    ideal_decomposition::PositiveSearch search;
    const auto ordinary=ideal_decomposition::decompose(ordinaryRing,consistency.projected,16,search);
    result.proof={{"candidate_decomposition_method",ordinary.method},{"candidate_decomposition_outcome",ordinary.outcome},
                  {"candidate_decomposition_complete",ordinary.complete}};
    if(!ordinary.complete)return result;
    const auto proofBytes=ordinary.details.dump().size();
    if(proofBytes>differential_decomposition::maxCertificateBytes-text.bytes)
        throw Error(7,"The singular jet candidate decomposition exceeds the certificate allowance.");
    text.bytes+=proofBytes;
    result.proof["candidate_decomposition_evidence"]=ordinary.details;
    auto branches=Json::array();
    result.complete=true;
    for(const auto& component:ordinary.components) {
        const auto candidate=reducedJetBasis(base,component.prime);
        if(!differential_decomposition::included(base,consistency.projected,candidate))
            throw Error(4,"A singular jet candidate radical did not contain the necessary projected equations.");
        Json branch={{"candidate_radical",text.list(base,candidate.generators)},
                     {"candidate_primary",text.list(base,component.primary)}};
        const auto restricted=base.divide(guard,candidate.generators);
        verifyCombination(base,guard,restricted.remainder,candidate.generators,restricted.quotients);
        if(restricted.remainder.empty()) {
            branch["proof"]="excluded_by_declared_guard";
            branch["guard_membership"]=text.list(base,restricted.quotients);
            branches.push_back(std::move(branch));
            continue;
        }
        std::optional<Json> extension;
        if(!delta.empty())
            for(const auto& prime:regular) {
                extension=extendRegularJet(base,prime,delta,numerators,horizontalField,candidate,text);
                if(extension)break;
            }
        if(extension) {
            branch.update(*extension);
            result.leaves.push_back({candidate.generators,"polynomial_regular_branch_extension"});
        } else {
            auto graph=closeJetGraph(base,candidate.generators,guard,numerators.size(),clocked,text);
            // A strictly smaller persistent graph can miss first jets that
            // leave this stratum. Never use that graph to exclude them.
            const bool covered=graph.complete&&!graph.empty&&
                differential_decomposition::included(base,graph.equations,candidate);
            branch["persistent_graph_certificate"]=std::move(graph.certificate);
            if(covered) {
                const auto method=graph.rational?"persistent_rational_jet_graph":"persistent_polynomial_jet_graph";
                branch["proof"]=method;
                branch["graph_equations"]=text.list(base,graph.equations);
                result.leaves.push_back({candidate.generators,method});
            } else {
                branch["proof"]="unresolved_local_realization";
                result.complete=false;
            }
        }
        branches.push_back(std::move(branch));
    }
    result.proof["branches"]=std::move(branches);
    result.proof["coverage"]=result.complete?"all_singular_candidates_covered":"partial_singular_candidate_cover";
    return result;
}
