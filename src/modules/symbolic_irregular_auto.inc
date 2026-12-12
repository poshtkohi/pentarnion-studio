// Constant Gaussian-rational flags for Laurent matrix systems.
namespace irregular_auto {
using fuchsian_transport::Point;
using irregular_stokes::add;
using irregular_stokes::copy;
using irregular_stokes::multiply;
using irregular_stokes::source;
using irregular_stokes::zero;

struct Matrix {
    slong rows,columns;
    std::vector<Point> entries;
    Matrix(slong n,slong m):rows(n),columns(m),entries(static_cast<std::size_t>(n*m)) {}
    Point& at(slong i,slong j) { return entries[static_cast<std::size_t>(i*columns+j)]; }
    const Point& at(slong i,slong j) const { return entries[static_cast<std::size_t>(i*columns+j)]; }
};

void negate(Point& result) {
    fmpq_neg(result.x.value,result.x.value);
    fmpq_neg(result.y.value,result.y.value);
}

Point inverse(const Point& input) {
    Point result;
    Rational norm,temp;
    fmpq_mul(norm.value,input.x.value,input.x.value);
    fmpq_mul(temp.value,input.y.value,input.y.value);
    fmpq_add(norm.value,norm.value,temp.value);
    fmpq_div(result.x.value,input.x.value,norm.value);
    fmpq_div(result.y.value,input.y.value,norm.value);
    fmpq_neg(result.y.value,result.y.value);
    return result;
}

bool coordinatesBounded(const Point& entry,flint_bitcnt_t bits) {
    return fmpz_bits(fmpq_numref(entry.x.value))<=bits&&fmpz_bits(fmpq_denref(entry.x.value))<=bits&&
           fmpz_bits(fmpq_numref(entry.y.value))<=bits&&fmpz_bits(fmpq_denref(entry.y.value))<=bits;
}

void checkSize(const Point& entry) {
    if(!coordinatesBounded(entry,4096))throw Error(7,"Gaussian-rational flag elimination exceeded the exact coefficient size limit.");
}

Matrix identity(slong order) {
    Matrix result(order,order);
    for(slong i=0;i<order;++i)fmpq_one(result.at(i,i).x.value);
    return result;
}

Matrix product(ScalarContext& context,const Matrix& a,const Matrix& b) {
    Matrix result(a.rows,b.columns);
    for(slong i=0;i<a.rows;++i)for(slong j=0;j<b.columns;++j)for(slong k=0;k<a.columns;++k) {
        if(zero(a.at(i,k))||zero(b.at(k,j)))continue;
        context.tick();
        add(result.at(i,j),multiply(a.at(i,k),b.at(k,j)));
        checkSize(result.at(i,j));
    }
    return result;
}

std::vector<slong> rowReduce(ScalarContext& context,Matrix& matrix,slong pivotColumns) {
    std::vector<slong> pivots;
    for(slong j=0,i=0;j<pivotColumns&&i<matrix.rows;++j) {
        slong row=i;
        while(row<matrix.rows&&zero(matrix.at(row,j)))++row;
        if(row==matrix.rows)continue;
        if(row!=i)for(slong k=0;k<matrix.columns;++k) {
            fmpq_swap(matrix.at(row,k).x.value,matrix.at(i,k).x.value);
            fmpq_swap(matrix.at(row,k).y.value,matrix.at(i,k).y.value);
        }
        const auto reciprocal=inverse(matrix.at(i,j));
        for(slong k=j;k<matrix.columns;++k) {
            context.tick();
            copy(matrix.at(i,k),multiply(matrix.at(i,k),reciprocal));
            checkSize(matrix.at(i,k));
        }
        for(slong r=0;r<matrix.rows;++r) {
            if(r==i||zero(matrix.at(r,j)))continue;
            Point factor(matrix.at(r,j));
            negate(factor);
            for(slong k=j;k<matrix.columns;++k) {
                context.tick();
                add(matrix.at(r,k),multiply(factor,matrix.at(i,k)));
                checkSize(matrix.at(r,k));
            }
        }
        pivots.push_back(j);
        ++i;
    }
    return pivots;
}

Matrix nullspace(ScalarContext& context,Matrix equations) {
    const auto pivots=rowReduce(context,equations,equations.columns);
    Matrix result(equations.columns,equations.columns-static_cast<slong>(pivots.size()));
    slong column=0;
    for(slong j=0;j<equations.columns;++j) {
        if(std::binary_search(pivots.begin(),pivots.end(),j))continue;
        fmpq_one(result.at(j,column).x.value);
        for(std::size_t row=0;row<pivots.size();++row) {
            auto& entry=result.at(pivots[row],column);
            copy(entry,equations.at(static_cast<slong>(row),j));
            negate(entry);
        }
        ++column;
    }
    return result;
}

Matrix inverse(ScalarContext& context,const Matrix& input) {
    const auto n=input.rows;
    Matrix augmented(n,2*n);
    for(slong i=0;i<n;++i) {
        for(slong j=0;j<n;++j)copy(augmented.at(i,j),input.at(i,j));
        fmpq_one(augmented.at(i,i+n).x.value);
    }
    if(rowReduce(context,augmented,n).size()!=static_cast<std::size_t>(n))
        throw Error(4,"An exact constant flag transformation was singular.");
    Matrix result(n,n);
    for(slong i=0;i<n;++i)for(slong j=0;j<n;++j)copy(result.at(i,j),augmented.at(i,n+j));
    return result;
}

struct Characteristic {
    fmpq_mat_t realification;
    fmpq_poly_t polynomial;
    fmpz_poly_t integerPolynomial;
    fmpz_poly_factor_t factors;
    explicit Characteristic(slong order) {
        fmpq_mat_init(realification,2*order,2*order);
        fmpq_poly_init(polynomial);
        fmpz_poly_init(integerPolynomial);
        fmpz_poly_factor_init(factors);
    }
    ~Characteristic() {
        fmpz_poly_factor_clear(factors);
        fmpz_poly_clear(integerPolynomial);
        fmpq_poly_clear(polynomial);
        fmpq_mat_clear(realification);
    }
    Characteristic(const Characteristic&)=delete;
    Characteristic& operator=(const Characteristic&)=delete;
};

struct Integer {
    fmpz_t value;
    Integer(){ fmpz_init(value); }
    ~Integer(){ fmpz_clear(value); }
    Integer(const Integer&)=delete;
    Integer& operator=(const Integer&)=delete;
};

std::optional<std::vector<Point>> spectrum(ScalarContext& context,const Matrix& matrix) {
    const auto n=matrix.rows;
    Characteristic exact(n);
    for(slong i=0;i<n;++i)for(slong j=0;j<n;++j) {
        const auto& entry=matrix.at(i,j);
        fmpq_set(fmpq_mat_entry(exact.realification,i,j),entry.x.value);
        fmpq_set(fmpq_mat_entry(exact.realification,n+i,n+j),entry.x.value);
        fmpq_neg(fmpq_mat_entry(exact.realification,i,n+j),entry.y.value);
        fmpq_set(fmpq_mat_entry(exact.realification,n+i,j),entry.y.value);
    }
    context.tick(static_cast<std::size_t>(n*n*n*n));
    fmpq_mat_charpoly(exact.polynomial,exact.realification);
    fmpq_poly_get_numerator(exact.integerPolynomial,exact.polynomial);
    if(std::abs(fmpz_poly_max_bits(exact.integerPolynomial))>4096)
        throw Error(7,"The exact characteristic polynomial exceeded the factorization size limit.");
    fmpz_poly_factor(exact.factors,exact.integerPolynomial);
    std::vector<Point> roots;
    Integer a,b,c,discriminant,temp;
    for(slong k=0;k<exact.factors->num;++k) {
        context.tick();
        const auto* factor=exact.factors->p+k;
        const auto degree=fmpz_poly_degree(factor);
        if(degree!=1&&degree!=2)return std::nullopt;
        fmpz_poly_get_coeff_fmpz(c.value,factor,0);
        fmpz_poly_get_coeff_fmpz(b.value,factor,1);
        Point root;
        if(degree==1) {
            fmpz_neg(c.value,c.value);
            fmpq_set_fmpz_frac(root.x.value,c.value,b.value);
        } else {
            fmpz_poly_get_coeff_fmpz(a.value,factor,2);
            fmpz_mul(discriminant.value,a.value,c.value);
            fmpz_mul_ui(discriminant.value,discriminant.value,4);
            fmpz_mul(temp.value,b.value,b.value);
            fmpz_sub(discriminant.value,discriminant.value,temp.value);
            if(fmpz_sgn(discriminant.value)<=0||!fmpz_is_square(discriminant.value))return std::nullopt;
            fmpz_sqrt(discriminant.value,discriminant.value);
            fmpz_mul_ui(a.value,a.value,2);
            fmpz_neg(b.value,b.value);
            fmpq_set_fmpz_frac(root.x.value,b.value,a.value);
            fmpq_set_fmpz_frac(root.y.value,discriminant.value,a.value);
            roots.push_back(root);
            fmpq_neg(root.y.value,root.y.value);
        }
        roots.push_back(root);
    }
    return roots;
}

Matrix eigenIntersection(ScalarContext& context,const Matrix& action,const Matrix& subspace,const Point& root) {
    auto equations=product(context,action,subspace);
    auto negativeRoot=Point(root);
    negate(negativeRoot);
    for(slong i=0;i<equations.rows;++i)for(slong j=0;j<equations.columns;++j)
        add(equations.at(i,j),multiply(negativeRoot,subspace.at(i,j)));
    return product(context,subspace,nullspace(context,std::move(equations)));
}

std::optional<Matrix> commonLine(ScalarContext& context,const std::vector<Matrix>& actions,
                                const std::vector<std::vector<Point>>& roots,slong n) {
    std::vector<Matrix> spaces;
    spaces.push_back(identity(n));
    for(std::size_t k=0;k<actions.size();++k) {
        std::vector<Matrix> next;
        for(const auto& space:spaces)for(const auto& candidate:roots[k]) {
            auto eigenspace=eigenIntersection(context,actions[k],space,candidate);
            if(eigenspace.columns)next.push_back(std::move(eigenspace));
        }
        if(next.empty())return std::nullopt;
        spaces=std::move(next);
    }
    auto& intersection=spaces.front();
    Matrix basis(n,n);
    slong pivot=0,column=1;
    while(zero(intersection.at(pivot,0)))++pivot;
    for(slong i=0;i<n;++i) {
        copy(basis.at(i,0),intersection.at(i,0));
        if(i!=pivot)fmpq_one(basis.at(i,column++).x.value);
    }
    return basis;
}

std::optional<Matrix> discoverFlag(ScalarContext& context,const std::vector<Matrix>& input) {
    const auto order=input.front().rows;
    std::vector<std::vector<Point>> roots;
    roots.reserve(input.size());
    for(const auto& block:input) {
        const auto candidates=spectrum(context,block);
        if(!candidates)return std::nullopt;
        roots.push_back(*candidates);
    }
    auto actions=input;
    auto gauge=identity(order);
    for(slong level=0;level<order-1;++level) {
        const auto remaining=order-level;
        const auto local=commonLine(context,actions,roots,remaining);
        if(!local)return std::nullopt;
        const auto back=inverse(context,*local);
        auto expanded=identity(order);
        for(slong i=0;i<remaining;++i)for(slong j=0;j<remaining;++j)
            copy(expanded.at(level+i,level+j),local->at(i,j));
        gauge=product(context,gauge,expanded);
        for(auto& action:actions) {
            const auto transformed=product(context,product(context,back,action),*local);
            Matrix quotient(remaining-1,remaining-1);
            for(slong i=1;i<remaining;++i) {
                if(!zero(transformed.at(i,0)))throw Error(4,"The proposed constant flag line is not invariant.");
                for(slong j=1;j<remaining;++j)copy(quotient.at(i-1,j-1),transformed.at(i,j));
            }
            action=std::move(quotient);
        }
    }
    return gauge;
}

Json reportCoordinates(ScalarContext& context,std::vector<Matrix> const& matrices,bool imaginary) {
    auto values=Json::array();
    for(const auto& matrix:matrices)for(const auto& entry:matrix.entries)
        values.push_back(source(context,imaginary?entry.y:entry.x));
    return {{"rows",matrices.size()*static_cast<std::size_t>(matrices.front().rows)},
            {"columns",matrices.front().columns},{"entries",std::move(values)}};
}

Json enclose(ScalarContext& context,const Json& request) {
    const auto order=request.value("matrix_order",0L),count=request.value("block_count",0L);
    const auto minPower=request.value("min_power",0L),bits=request.value("bits",128L);
    const auto steps=request.value("max_steps",1024L);
    const auto& rays=request.value("rays",Json::array());
    const auto& bridge=request.value("bridge",Json::array());
    if(order<2||order>8||count<1||count>16||minPower< -8||minPower>8||bits<32||bits>512||
       steps<1||steps>4096||!rays.is_array()||(!rays.empty()&&rays.size()!=4)||
       !bridge.is_array()||(rays.empty()&&!bridge.empty())||bridge.size()%2||
       bridge.size()>24||context.complex()||context.approximate()||!context.conditions().empty())
        throw Error(1,"Use one to sixteen exact Laurent blocks of order 2..8 and, optionally, two exact complex rays.");
    auto entries=fuchsian_singular_connection::readComplexEntries(context,request.at("entries"),
        request.value("imaginary_blocks",Json::array()),static_cast<std::size_t>(count*order*order));
    const auto rayA=rays.empty()?Point{}:fuchsian_transport::readPoint(context,rays,0);
    const auto rayB=rays.empty()?Point{}:fuchsian_transport::readPoint(context,rays,2);
    if(!rays.empty()&&(zero(rayA)||zero(rayB)))throw Error(1,"The sector rays must be nonzero.");
    std::vector<Point> waypoints;
    for(std::size_t i=0;i<bridge.size();i+=2)waypoints.push_back(fuchsian_transport::readPoint(context,bridge,i));
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Sectorial connection coefficients must be closed exact Gaussian rationals.");
    std::vector<Matrix> blocks;
    for(slong k=0;k<count;++k) {
        blocks.emplace_back(order,order);
        for(slong i=0;i<order;++i)for(slong j=0;j<order;++j)
            copy(blocks.back().at(i,j),entries[static_cast<std::size_t>((k*order+i)*order+j)]);
    }
    auto report=base("rigorous_enclosure","constant_gaussian_rational_flag_sector_connection");
    report.update({{"matrix_order",order},{"block_count",count},{"min_power",minPower},
        {"method","Exact common invariant flag and certified triangular sector transport"}});
    const auto gauge=discoverFlag(context,blocks);
    if(!gauge) {
        report.update({{"outcome","constant_flag_unavailable"},{"normal_form_outcome","no_common_flag_over_Qi"},
            {"verification","exact_verified"},{"evidence","exact_characteristic_factorization_and_eigenspace_search"},
            {"text","The Laurent coefficient blocks have no common complete flag over the Gaussian rationals."}});
        return report;
    }
    const auto back=inverse(context,*gauge);
    std::vector<Matrix> converted;
    for(const auto& block:blocks) {
        const auto db=product(context,block,*gauge);
        converted.push_back(product(context,back,db));
        const auto bd=product(context,*gauge,converted.back());
        for(slong i=0;i<order;++i)for(slong j=0;j<order;++j) {
            if((i>j&&!zero(converted.back().at(i,j)))||!fuchsian_transport::equal(bd.at(i,j),db.at(i,j)))
                throw Error(4,"Exact substitution failed to verify the discovered upper-triangular gauge.");
        }
    }
    const std::vector<Matrix> basis{*gauge};
    report.update({{"normal_form_outcome","verified_constant_flag"},{"verification","exact_verified"},
        {"evidence","exact_gauge_identity"},{"gauge_real",reportCoordinates(context,basis,false)},
        {"gauge_imaginary",reportCoordinates(context,basis,true)},
        {"normal_form_real",reportCoordinates(context,converted,false)},
        {"normal_form_imaginary",reportCoordinates(context,converted,true)}});
    if(rays.empty()) {
        report.update({{"outcome","normal_form_only"},{"text","Verified the constant triangular gauge."}});
        return report;
    }
    slong degree=1;
    for(slong k=0;k<count;++k)for(slong i=0;i<order;++i) {
        if(zero(converted[k].at(i,i)))continue;
        const auto power=minPower+k;
        if(power<0||power>=8) {
            report.update({{"outcome","normal_form_only"},{"diagnostic","Sector integration requires polynomial diagonal primitives of degree at most eight."}});
            return report;
        }
        degree=std::max(degree,power+1);
    }

    std::vector<Point> modes(static_cast<std::size_t>(order*degree)),coupling;
    coupling.reserve(static_cast<std::size_t>(order*(order-1)*count/2));
    for(slong i=0;i<order;++i)for(slong j=i+1;j<order;++j)for(const auto& block:converted)
        coupling.push_back(block.at(i,j));
    for(slong k=0;k<count;++k) {
        const auto power=minPower+k;
        if(power<0||power>=degree)continue;
        for(slong i=0;i<order;++i) {
            const auto& diagonal=converted[k].at(i,i);
            auto& primitive=modes[static_cast<std::size_t>(i*degree+power)];
            Rational exponent;
            fmpq_set_si(exponent.value,power+1,1);
            fmpq_div(primitive.x.value,diagonal.x.value,exponent.value);
            fmpq_div(primitive.y.value,diagonal.y.value,exponent.value);
        }
    }
    slong covering=0;
    for(slong i=0;i<order;++i)for(slong k=1;k<=degree;++k)
        if(!zero(modes[static_cast<std::size_t>(i*degree+k-1)]))covering=std::gcd(covering,k);
    try {
        report.update(irregular_polynomial::strict_upper::enclose(context,order,degree,count,minPower,bits,steps,
            covering,modes,coupling,rayA,rayB,waypoints));
        report["method"]="Exact common invariant flag and certified ordered sector transport";
        if(report.at("outcome")!="enclosed") {
            report["verification"]="exact_verified";
            report["evidence"]="exact_gauge_identity";
        }
    } catch(const Error& error) {
        if(error.status!=1)throw;
        report.update({{"outcome","normal_form_only"},{"diagnostic",error.what()}});
    }
    return report;
}
} // namespace irregular_auto
