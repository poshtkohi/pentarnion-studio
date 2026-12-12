namespace fuchsian_monodromy {

struct Point {
    Rational real, imaginary;
    bool operator==(const Point&) const = default;
};

struct Pole {
    Point point;
    Rational residue;
};

Rational constant(Ring& ring, const Json& source) {
    const auto polynomial = ring.polynomial(source);
    if (!constantPolynomial(polynomial))
        throw Error(1, "Path coordinates and residues must be exact rational constants.");
    return constantCoefficient(polynomial);
}

Point readPoint(Ring& ring, const Json& source, std::size_t index) {
    return {constant(ring, source.at(index)), constant(ring, source.at(index + 1))};
}

Point relative(const Point& point, const Point& pole) {
    Point difference{point.real - pole.real, point.imaginary - pole.imaginary};
    checkCoefficient(difference.real);
    checkCoefficient(difference.imaginary);
    return difference;
}

int positiveRayCrossing(const Rational& a, const Rational& b, const Rational& determinant) {
    if (a <= 0 && b > 0 && determinant > 0) return 1;
    if (b <= 0 && a > 0 && determinant < 0) return -1;
    return 0;
}

Json compute(Ring& ring, const Json& request) {
    const auto& entries = request.at("entries");
    const auto& poleEntries = request.at("poles");
    const auto vertexCount = request.value("vertex_count", std::size_t{0});
    if (vertexCount < 4 || vertexCount > 257 || !entries.is_array() ||
        entries.size() != 2 * vertexCount || !poleEntries.is_array() || poleEntries.empty() ||
        poleEntries.size() % 3 || poleEntries.size() > 48 || ring.context.approximate() || ring.context.complex())
        throw Error(1, "Use 4..257 exact path vertices and 1..16 distinct Gaussian-rational poles with real rational residues.");

    std::vector<Point> vertices;
    for (std::size_t i = 0; i < vertexCount; ++i) vertices.push_back(readPoint(ring, entries, 2 * i));
    if (vertices.front() != vertices.back())
        throw Error(1, "The first and last vertices must coincide exactly.");
    std::vector<Pole> poles;
    for (std::size_t i = 0; i < poleEntries.size(); i += 3) {
        const auto point = readPoint(ring, poleEntries, i);
        const auto residue = constant(ring, poleEntries.at(i + 2));
        if (residue == 0)
            throw Error(1, "A listed pole must have a nonzero residue.");
        if (std::any_of(poles.begin(), poles.end(), [&](const Pole& other) { return other.point == point; }))
            throw Error(1, "Pole locations must be distinct.");
        poles.push_back({point, residue});
    }
    if (!ring.context.conditions().empty())
        throw Error(1, "Path vertices and residues must be unconditional exact rational values.");

    Rational turns = 0;
    std::vector<Polynomial> windings;
    for (std::size_t i = 0; i < poles.size(); ++i) {
        const auto& pole = poles[i];
        auto a = relative(vertices.front(), pole.point);
        int winding = 0, rotatedWinding = 0;
        for (std::size_t j = 1; j < vertices.size(); ++j) {
            ring.context.tick();
            auto b = relative(vertices[j], pole.point);
            const Rational determinant = a.real * b.imaginary - a.imaginary * b.real;
            checkCoefficient(determinant);
            if (determinant == 0) {
                const Rational dot = a.real * b.real + a.imaginary * b.imaginary;
                checkCoefficient(dot);
                if (dot <= 0) {
                    auto report = status("pole_contact_verified", "path_hits_listed_pole");
                    report["execution"] = "partial";
                    report["outcome"] = "pole_on_path";
                    report["pole_count"] = poles.size();
                    report["edge_count"] = vertexCount - 1;
                    report["bad_pole"] = i + 1;
                    report["bad_edge"] = j;
                    report["text"] = "The path meets a listed pole.";
                    return report;
                }
            }
            winding += positiveRayCrossing(a.imaginary, b.imaginary, determinant);
            // A clockwise quarter turn preserves determinant and makes the
            // original positive imaginary ray the positive real ray.
            rotatedWinding += positiveRayCrossing(-a.real, -b.real, determinant);
            a = std::move(b);
        }
        if (winding != rotatedWinding)
            throw Error(4, "The two exact oriented-ray checks returned different winding numbers.");
        windings.push_back(ring.constant(winding));
        turns += Rational(winding) * pole.residue;
        checkCoefficient(turns);
    }

    const Integer den = denominator(turns);
    Integer phaseNumerator = numerator(turns) % den;
    if (phaseNumerator < 0) phaseNumerator += den;
    const Rational phase = Rational(phaseNumerator) / Rational(den);
    const Integer order = denominator(phase);
    auto report = result(ring, {ring.constant(phase)}, "exact_monodromy_verified",
                         "closed_polygonal_scalar_fuchsian_continuation");
    report["outcome"] = "certified";
    report["pole_count"] = poles.size();
    report["edge_count"] = vertexCount - 1;
    report["total_turns"] = ring.source(ring.constant(turns));
    report["multiplier_order"] = ring.source(ring.constant(Rational(order)));
    report["winding_numbers"] = result(ring, windings, "exact_residual_verified");
    report["multiplier"] = phase == 0 ? "1" : "exp(2*pi*I*(" + phase.str() + "))";
    report["evidence"] = "two_exact_oriented_rays_and_residue_sum";
    report["text"] = "Closed-path continuation multiplies the solution by " +
                     report.at("multiplier").get<std::string>() + ".";
    return report;
}

using ResidueMatrix=std::vector<Rational>;

bool zeroMatrix(const ResidueMatrix& matrix) {
    return std::all_of(matrix.begin(),matrix.end(),[](const Rational& entry){return entry==0;});
}

ResidueMatrix matrixProduct(Ring& ring,const ResidueMatrix& left,const ResidueMatrix& right,std::size_t order) {
    ResidueMatrix result(order*order);
    for(std::size_t row=0;row<order;++row)
        for(std::size_t col=0;col<order;++col)
            for(std::size_t k=0;k<order;++k) {
                ring.context.tick();
                auto& entry=result[row*order+col];
                entry+=left[row*order+k]*right[k*order+col];
                checkCoefficient(entry);
            }
    return result;
}

Json matrixMonodromy(Ring& ring,const Json& request) {
    const auto& poles=request.at("poles");
    const auto& entries=request.at("residues");
    const auto order=request.value("matrix_order",std::size_t{0});
    if(order<2||order>4||!poles.is_array()||poles.empty()||poles.size()%2!=0||poles.size()>32||
       !entries.is_array()||entries.size()!=poles.size()/2*order*order||
       ring.context.approximate()||ring.context.complex())
        throw Error(1,"Supply exact pole coordinates and one square rational residue of order 2..4 per pole.");
    auto pathRequest=request;
    auto scalarPoles=Json::array();
    std::vector<ResidueMatrix> residues;
    for(std::size_t i=0;i<poles.size()/2;++i) {
        scalarPoles.push_back(poles.at(2*i));
        scalarPoles.push_back(poles.at(2*i+1));
        scalarPoles.push_back("1");
        auto& block=residues.emplace_back();
        for(std::size_t j=0;j<order*order;++j)
            block.push_back(constant(ring,entries.at(i*order*order+j)));
        if(zeroMatrix(block))throw Error(1,"Every listed pole must have a nonzero residue matrix.");
    }
    pathRequest["poles"]=std::move(scalarPoles);
    auto report=compute(ring,pathRequest);
    report["matrix_order"]=order;
    if(report.at("outcome")=="pole_on_path")return report;
    const auto& windings=report.at("winding_numbers").at("entries");
    ResidueMatrix weighted(order*order);
    for(std::size_t i=0;i<residues.size();++i) {
        const auto winding=constant(ring,windings.at(i));
        for(std::size_t j=0;j<weighted.size();++j) {
            ring.context.tick();
            weighted[j]+=winding*residues[i][j];
            checkCoefficient(weighted[j]);
        }
    }
    auto matrixReport=status("path_windings_verified","commuting_nilpotent_matrix_residue_sum");
    matrixReport.update({{"execution","partial"},{"matrix_order",order},{"pole_count",residues.size()},
        {"edge_count",report.at("edge_count")},{"winding_numbers",report.at("winding_numbers")}});
    for(std::size_t i=0;i<residues.size();++i)
        for(std::size_t j=i+1;j<residues.size();++j)
            if(matrixProduct(ring,residues[i],residues[j],order)!=matrixProduct(ring,residues[j],residues[i],order)) {
                matrixReport["outcome"]="noncommuting_residues";
                matrixReport["noncommuting_poles"]={i+1,j+1};
                matrixReport["text"]="The selected commuting-residue monodromy formula does not apply.";
                return matrixReport;
            }
    ResidueMatrix identity(order*order);
    for(std::size_t i=0;i<order;++i)identity[i*order+i]=1;
    std::vector<ResidueMatrix> powers{identity};
    auto current=weighted;
    for(std::size_t k=1; k<order&&!zeroMatrix(current);++k) {
        powers.push_back(current);
        current=matrixProduct(ring,current,weighted,order);
    }
    if(!zeroMatrix(current)) {
        matrixReport["outcome"]="nonnilpotent_weighted_sum";
        matrixReport["text"]="The winding-weighted sum does not have a terminating exponential.";
        return matrixReport;
    }
    std::vector<ResidueMatrix> series=powers;
    Rational factorial=1;
    for(std::size_t k=1;k<series.size();++k) {
        factorial*=k;
        for(auto& entry:series[k])entry/=factorial;
    }
    // Independently check E'(z)=S*E(z) and the constant term E(0)=I.
    if(series.front()!=identity)throw Error(4,"The matrix exponential has the wrong initial value.");
    for(std::size_t k=0;k<series.size();++k) {
        auto derivative=k+1<series.size()?series[k+1]:ResidueMatrix(order*order);
        for(auto& entry:derivative)entry*=k+1;
        if(derivative!=matrixProduct(ring,weighted,series[k],order))
            throw Error(4,"The finite matrix exponential failed its exact differential identity.");
    }

    auto& context=ring.context;
    const auto realZero=context.rational("0");
    std::vector<Expr> real(order*order,realZero),imaginary(order*order,realZero);
    const auto twoPi=context.mul(context.rational("2"),context.pi());
    for(std::size_t k=0;k<series.size();++k) {
        const auto scale=context.pow(twoPi,static_cast<int>(k));
        auto& part=k%2==0?real:imaginary;
        for(std::size_t j=0;j<part.size();++j) {
            const Rational coefficient=k%4<2?series[k][j]:-series[k][j];
            if(coefficient!=0)part[j]=context.add(part[j],context.mul(context.rational(coefficient.str()),scale));
        }
    }
    const auto encode=[&](const std::vector<Expr>& part) {
        auto values=Json::array();
        for(const auto& entry:part)values.push_back(context.source(entry));
        return values;
    };
    matrixReport["execution"]="completed";
    matrixReport["representation"]="exact_expression";
    matrixReport["verification"]="exact_matrix_monodromy_verified";
    matrixReport["evidence"]="two_oriented_rays_commutators_nilpotence_and_exponential_identity";
    matrixReport["outcome"]="certified";
    matrixReport["nilpotence_index"]=powers.size();
    matrixReport["rows"]=order;
    matrixReport["columns"]=order;
    matrixReport["entries"]=encode(real);
    matrixReport["imaginary_value"]={{"rows",order},{"columns",order},{"entries",encode(imaginary)}};
    matrixReport["text"]="The normalized closed-path monodromy has certified real and imaginary parts.";
    return matrixReport;
}

} // namespace fuchsian_monodromy
