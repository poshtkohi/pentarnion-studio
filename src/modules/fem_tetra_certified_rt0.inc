struct Rt0Flux {
    std::array<Polynomial,3> flux;
    Rational divergence;
    std::array<double,4> preview;
};

Rt0Flux interpolateFlux(const mfem::Mesh& mesh,const mfem::Array<int>& vertices,const CellMap& map,
                        const std::array<Polynomial,3>& physical,VolumeWork& work) {
    static constexpr std::array<unsigned,8> factorial{1,1,2,6,24,120,720,5040};
    std::array<Triple,4> points{};
    for(unsigned i=0;i<4;++i)for(unsigned d=0;d<3;++d)
        points[i][d]=dyadic(mesh.GetVertex(vertices[i])[d]);
    std::array<Triple,4> normals{};
    std::array<Rational,4> moments{};
    std::array<unsigned,4> first{};
    Triple affine{};
    Rational radial=0;
    for(unsigned opposite=0;opposite<4;++opposite) {
        const auto i=(opposite+1)%4,j=(opposite+2)%4,k=(opposite+3)%4;
        first[opposite]=i;
        Triple edgeA,edgeB,inward;
        for(unsigned d=0;d<3;++d) {
            edgeA[d]=points[j][d]-points[i][d];
            edgeB[d]=points[k][d]-points[i][d];
            inward[d]=points[opposite][d]-points[i][d];
        }
        auto& normal=normals[opposite];
        normal=cross(edgeA,edgeB);
        const auto orientation=dot(normal,inward);
        if(orientation>0)for(auto& value:normal)value=-value;
        if(dot(normal,inward)!=-map.determinant)
            throw Failure(PENTA_NUMERIC_INTERNAL,"RT0 outward face orientation failed the exact volume check.");
        CoordinatePowers powers;
        for(unsigned d=0;d<3;++d) {
            Polynomial coordinate;
            accumulate(coordinate,{},points[i][d]);
            accumulate(coordinate,{1,0,0},edgeA[d]);
            accumulate(coordinate,{0,1,0},edgeB[d]);
            powers[d][0].emplace(Degree{},1);
            for(unsigned p=1;p<=maxPhysicalFluxDegree;++p)
                powers[d][p]=product(powers[d][p-1],coordinate,work);
        }
        Polynomial trace;
        for(unsigned d=0;d<3;++d)
            if(normal[d]!=0)add(trace,pullback(physical[d],powers,work),normal[d],work);
        for(const auto& [powers2,coefficient]:trace) {
            work.check(4);
            const auto [a,b,c]=powers2;
            if(c||a+b>maxPhysicalFluxDegree)
                throw Failure(PENTA_NUMERIC_INTERNAL,"Unexpected non-triangular RT0 face polynomial.");
            moments[opposite]+=coefficient*factorial[a]*factorial[b]/factorial[a+b+2];
        }
        const Rational multiplier=2*moments[opposite]/map.determinant;
        radial+=multiplier;
        for(unsigned d=0;d<3;++d)affine[d]-=multiplier*points[opposite][d];
    }
    for(unsigned i=0;i<4;++i) {
        auto faceValue=affine;
        for(unsigned d=0;d<3;++d)faceValue[d]+=radial*points[first[i]][d];
        if(dot(faceValue,normals[i])!=2*moments[i])
            throw Failure(PENTA_NUMERIC_INTERNAL,"The reconstructed RT0 flux failed an exact face-moment check.");
    }
    Rt0Flux result;
    result.divergence=3*radial;
    for(unsigned d=0;d<3;++d) {
        Degree coordinate{};
        coordinate[d]=1;
        accumulate(result.flux[d],{},affine[d]);
        accumulate(result.flux[d],coordinate,radial);
        result.preview[d]=affine[d].convert_to<double>();
    }
    result.preview[3]=radial.convert_to<double>();
    if(std::any_of(result.preview.begin(),result.preview.end(),[](double x){return !std::isfinite(x);}))
        throw Failure(PENTA_NUMERIC_DOMAIN,"RT0 flux coefficients exceed the binary64 preview range.");
    return result;
}

