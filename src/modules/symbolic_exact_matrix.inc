template<class Entry> struct CertifiedMatrix {
    std::size_t rows, columns;
    std::vector<Entry> entries;

    CertifiedMatrix(std::size_t m, std::size_t n) : rows(m),columns(n),entries(m*n) {}
    Entry& operator()(std::size_t row,std::size_t col) { return entries[row*columns+col]; }
    const Entry& operator()(std::size_t row,std::size_t col) const { return entries[row*columns+col]; }
    bool operator==(const CertifiedMatrix&) const = default;
};

using ExactMatrix=CertifiedMatrix<Number>;

template<class Entry=Number>
inline CertifiedMatrix<Entry> exactIdentity(std::size_t dimension) {
    CertifiedMatrix<Entry> result(dimension,dimension);
    for(std::size_t i=0;i<dimension;++i)result(i,i)=Entry{1};
    return result;
}

inline ExactMatrix exactMatrixInput(const std::vector<Polynomial>& input,std::size_t rows,std::size_t columns) {
    if(input.size()!=rows*columns)
        throw Error(1,"The exact matrix entries do not match the declared shape.");
    ExactMatrix result(rows,columns);
    for(std::size_t i=0;i<input.size();++i)result.entries[i]=closed(input[i]);
    return result;
}

template<class Arithmetic,class Entry>
inline CertifiedMatrix<Entry> exactProduct(Arithmetic& field,const CertifiedMatrix<Entry>& a,
                                            const CertifiedMatrix<Entry>& b) {
    if(a.columns!=b.rows)throw Error(4,"Invalid matrix certificate dimensions.");
    CertifiedMatrix<Entry> result(a.rows,b.columns);
    for(std::size_t row=0;row<a.rows;++row)
        for(std::size_t col=0;col<b.columns;++col)
            for(std::size_t i=0;i<a.columns;++i)
                result(row,col)=field.add(result(row,col),field.multiply(a(row,i),b(i,col)));
    return result;
}

template<class Entry> struct CertifiedReduction {
    CertifiedMatrix<Entry> rref,transform,inverse;
    std::vector<std::size_t> pivots;

    explicit CertifiedReduction(const CertifiedMatrix<Entry>& input)
        : rref(input),transform(exactIdentity<Entry>(input.rows)),inverse(transform) {}
};

using ExactReduction=CertifiedReduction<Number>;

template<class Arithmetic,class Entry>
inline CertifiedReduction<Entry> exactReduce(Arithmetic& field,const CertifiedMatrix<Entry>& original) {
    CertifiedReduction<Entry> result(original);
    auto& reduced=result.rref;
    auto& transform=result.transform;
    auto& inverse=result.inverse;
    for(std::size_t col=0;col<reduced.columns;++col) {
        const auto pivot=result.pivots.size();
        auto row=pivot;
        while(row<reduced.rows&&reduced(row,col)==Entry{})++row;
        if(row==reduced.rows)continue;
        for(std::size_t j=0;j<reduced.columns;++j)std::swap(reduced(pivot,j),reduced(row,j));
        for(std::size_t j=0;j<reduced.rows;++j) {
            std::swap(transform(pivot,j),transform(row,j));
            std::swap(inverse(j,pivot),inverse(j,row));
        }

        const auto leading=reduced(pivot,col);
        const auto scale=field.reciprocal(leading);
        for(std::size_t j=col;j<reduced.columns;++j)
            reduced(pivot,j)=field.multiply(reduced(pivot,j),scale);
        for(std::size_t j=0;j<reduced.rows;++j) {
            transform(pivot,j)=field.multiply(transform(pivot,j),scale);
            inverse(j,pivot)=field.multiply(inverse(j,pivot),leading);
        }

        for(std::size_t i=0;i<reduced.rows;++i) {
            if(i==pivot||reduced(i,col)==Entry{})continue;
            const auto factor=reduced(i,col);
            const auto negative=field.negate(factor);
            for(std::size_t j=col;j<reduced.columns;++j)
                reduced(i,j)=field.add(reduced(i,j),field.multiply(negative,reduced(pivot,j)));
            for(std::size_t j=0;j<reduced.rows;++j) {
                transform(i,j)=field.add(transform(i,j),field.multiply(negative,transform(pivot,j)));
                inverse(j,pivot)=field.add(inverse(j,pivot),field.multiply(factor,inverse(j,i)));
            }
        }
        result.pivots.push_back(col);
    }
    return result;
}

template<class Arithmetic,class Entry>
inline void checkReduction(Arithmetic& field,const CertifiedMatrix<Entry>& original,
                           const CertifiedReduction<Entry>& result) {
    const auto& reduced=result.rref;
    const auto rank=result.pivots.size();
    if(rank>std::min(reduced.rows,reduced.columns))
        throw Error(4,"The exact row echelon form exceeds its rank bound.");
    for(std::size_t i=0;i<rank;++i) {
        if(result.pivots[i]>=reduced.columns||(i && result.pivots[i]<=result.pivots[i-1]))
            throw Error(4,"The exact row echelon form has invalid pivot columns.");
    }
    if(exactProduct(field,result.transform,original)!=reduced ||
       exactProduct(field,result.transform,result.inverse)!=exactIdentity<Entry>(reduced.rows))
        throw Error(4,"Exact matrix row transformation or inverse failed verification.");
    for(std::size_t row=0;row<reduced.rows;++row) {
        const auto beforePivot=row<rank?result.pivots[row]:reduced.columns;
        for(std::size_t col=0;col<beforePivot;++col)
            if(reduced(row,col)!=Entry{})throw Error(4,"The exact row echelon form has an invalid leading entry.");
        for(std::size_t pivot=0;pivot<rank;++pivot)
            if(reduced(row,result.pivots[pivot])!=Entry{row==pivot?1:0})
                throw Error(4,"The exact row echelon form has an invalid pivot column.");
    }
}

template<class Arithmetic,class Entry>
inline CertifiedMatrix<Entry> exactRightKernel(Arithmetic& field,const CertifiedReduction<Entry>& result) {
    const auto columns=result.rref.columns;
    const auto rank=result.pivots.size();
    CertifiedMatrix<Entry> kernel(columns,columns-rank);
    std::size_t freeIndex=0;
    for(std::size_t col=0;col<columns;++col) {
        if(std::binary_search(result.pivots.begin(),result.pivots.end(),col))continue;
        kernel(col,freeIndex)=Entry{1};
        for(std::size_t row=0;row<rank;++row)
            kernel(result.pivots[row],freeIndex)=field.negate(result.rref(row,col));
        ++freeIndex;
    }
    return kernel;
}

template<class Entry>
struct CertifiedSolution {
    std::string kind="no_rhs";
    CertifiedMatrix<Entry> particular,witness;
    Entry witnessResidual;

    explicit CertifiedSolution(std::size_t rows,std::size_t columns) : particular(columns,0),witness(0,rows) {}
};

template<class Arithmetic,class Entry>
inline CertifiedSolution<Entry> exactSolve(Arithmetic& field,const CertifiedMatrix<Entry>& original,const CertifiedReduction<Entry>& result,
                               const std::optional<CertifiedMatrix<Entry>>& rhs) {
    CertifiedSolution<Entry> output(original.rows,original.columns);
    if(!rhs)return output;
    const auto transformed=exactProduct(field,result.transform,*rhs);
    const auto rank=result.pivots.size();
    for(std::size_t i=rank;i<original.rows;++i) {
        if(transformed(i,0)==Entry{})continue;
        output.kind="inconsistent";
        output.witness=CertifiedMatrix<Entry>(1,original.rows);
        for(std::size_t col=0;col<original.rows;++col)output.witness(0,col)=result.transform(i,col);
        output.witnessResidual=exactProduct(field,output.witness,*rhs)(0,0);
        if(exactProduct(field,output.witness,original)!=CertifiedMatrix<Entry>(1,original.columns) ||
           output.witnessResidual==Entry{} || output.witnessResidual!=transformed(i,0))
            throw Error(4,"The exact inconsistency witness failed verification.");
        return output;
    }
    output.kind=rank==original.columns?"unique":"affine_family";
    output.particular=CertifiedMatrix<Entry>(original.columns,1);
    for(std::size_t row=0;row<rank;++row)output.particular(result.pivots[row],0)=transformed(row,0);
    if(exactProduct(field,original,output.particular)!=*rhs)
        throw Error(4,"The exact particular solution failed residual verification.");
    return output;
}

template<class Arithmetic,class Entry>
inline Json exactMatrixRepresentation(ScalarContext& context,const Arithmetic& field,const CertifiedMatrix<Entry>& matrix) {
    auto entries=Json::array();
    for(const auto& entry:matrix.entries) {
        context.tick();
        entries.push_back(field.source(entry));
    }
    return {{"rows",matrix.rows},{"columns",matrix.columns},{"entries",std::move(entries)}};
}

template<class Arithmetic,class Entry>
inline Json exactMatrixAnalysis(ScalarContext& context,Arithmetic& field,const CertifiedMatrix<Entry>& original,
                                const std::optional<CertifiedMatrix<Entry>>& rhs) {
    const auto reduction=exactReduce(field,original);
    checkReduction(field,original,reduction);
    const auto rank=reduction.pivots.size();
    const auto right=exactRightKernel(field,reduction);
    if(exactProduct(field,original,right)!=CertifiedMatrix<Entry>(original.rows,right.columns))
        throw Error(4,"The exact right nullspace failed residual verification.");

    CertifiedMatrix<Entry> rowBasis(rank,original.columns),columnBasis(original.rows,rank),
        left(original.rows-rank,original.rows);
    for(std::size_t i=0;i<rank;++i) {
        for(std::size_t col=0;col<original.columns;++col)rowBasis(i,col)=reduction.rref(i,col);
        for(std::size_t row=0;row<original.rows;++row)columnBasis(row,i)=original(row,reduction.pivots[i]);
    }
    for(std::size_t row=0;row<left.rows;++row)
        for(std::size_t col=0;col<left.columns;++col)left(row,col)=reduction.transform(rank+row,col);
    if(exactProduct(field,columnBasis,rowBasis)!=original)
        throw Error(4,"The exact original-column and row basis reconstruction failed verification.");

    const auto solved=exactSolve(field,original,reduction,rhs);
    auto report=exactMatrixRepresentation(context,field,reduction.rref);
    report["rank"]=rank;
    report["nullity"]=right.columns;
    report["left_nullity"]=left.rows;
    report["pivot_columns"]=Json::array();
    for(const auto col:reduction.pivots)report["pivot_columns"].push_back(col+1);
    report["solution_kind"]=solved.kind;
    report["witness_rhs"]=field.source(solved.witnessResidual);
    report["matrices"]={
        {"row_basis",exactMatrixRepresentation(context,field,rowBasis)},
        {"column_basis",exactMatrixRepresentation(context,field,columnBasis)},
        {"nullspace",exactMatrixRepresentation(context,field,right)},
        {"left_nullspace",exactMatrixRepresentation(context,field,left)},
        {"row_transform",exactMatrixRepresentation(context,field,reduction.transform)},
        {"row_transform_inverse",exactMatrixRepresentation(context,field,reduction.inverse)},
        {"particular",exactMatrixRepresentation(context,field,solved.particular)},
        {"inconsistency_witness",exactMatrixRepresentation(context,field,solved.witness)}
    };
    return report;
}

inline Integer dimensionExponentGcd(Field& field,Integer a,Integer b) {
    a=abs(a);
    b=abs(b);
    while(b!=0) {
        field.tick();
        Integer remainder=a%b;
        a=std::move(b);
        b=std::move(remainder);
    }
    return a;
}

inline Json dimensionlessLattice(ScalarContext& context,Field& field,const ExactMatrix& dimensions,
                                 ExactMatrix* exponentBasis=nullptr) {
    using integer_matrix::IntegerMatrix;
    IntegerMatrix integer(dimensions.rows,std::vector<Integer>(dimensions.columns));
    for(std::size_t row=0;row<dimensions.rows;++row) {
        Integer denominatorLcm=1;
        for(std::size_t column=0;column<dimensions.columns;++column) {
            const Integer divisor=denominator(dimensions(row,column).scalar);
            denominatorLcm=(denominatorLcm/dimensionExponentGcd(field,denominatorLcm,divisor))*divisor;
            integer_matrix::requireBitLimit(denominatorLcm,integer_matrix::formBits,"Clearing dimension denominators");
        }
        for(std::size_t column=0;column<dimensions.columns;++column) {
            const auto& coefficient=dimensions(row,column).scalar;
            integer[row][column]=numerator(coefficient)*(denominatorLcm/denominator(coefficient));
            integer_matrix::requireBitLimit(integer[row][column],integer_matrix::formBits,"Clearing dimension denominators");
        }
    }

    // A verified unimodular right transform is bijective on Z^n. The
    // nonzero Smith pivots force the first rank coordinates to vanish.
    const auto form=smith::reduce(context,integer);
    smith::verify(context,integer,form);
    ExactMatrix groups(dimensions.columns,dimensions.columns-form.rank);
    for(std::size_t row=0;row<groups.rows;++row)
        for(std::size_t column=0;column<groups.columns;++column)
            groups(row,column).scalar=Rational(form.right[row][form.rank+column]);
    if(exactProduct(field,dimensions,groups)!=ExactMatrix(dimensions.rows,groups.columns))
        throw Error(4,"The integer dimension kernel failed exact balance of the original rational exponents.");

    auto report=exactMatrixRepresentation(context,field,groups);
    report["dimension_rank"]=form.rank;
    report["groups"]=groups.columns;
    report["base_dimensions"]=dimensions.rows;
    report["quantities"]=dimensions.columns;
    report["basis_scope"]="saturated_integer_nullspace";
    if(exponentBasis)*exponentBasis=std::move(groups);
    return report;
}

inline Json dimensionlessGroups(ScalarContext& context,Field& field,const ExactMatrix& dimensions,bool lattice) {
    if(lattice)return dimensionlessLattice(context,field,dimensions);
    const auto reduced=exactReduce(field,dimensions);
    checkReduction(field,dimensions,reduced);
    auto groups=exactRightKernel(field,reduced);
    for(std::size_t col=0;col<groups.columns;++col) {
        Integer commonDenominator=1;
        for(std::size_t row=0;row<groups.rows;++row) {
            const Integer d=denominator(groups(row,col).scalar);
            commonDenominator=(commonDenominator/dimensionExponentGcd(field,commonDenominator,d))*d;
            checkCoefficient(Rational(commonDenominator));
        }
        Integer content=0;
        for(std::size_t row=0;row<groups.rows;++row) {
            auto& value=groups(row,col);
            const auto& scalar=value.scalar;
            const Integer integer=numerator(scalar)*(commonDenominator/denominator(scalar));
            content=dimensionExponentGcd(field,content,integer);
            value.scalar=Rational(integer);
            checkCoefficient(value.scalar);
        }
        // Each rational nullspace column has a distinct free coordinate equal
        // to 1. Scaling by its least common denominator preserves rank and
        // produces a primitive integer vector with that coordinate positive.
        if(content!=1)throw Error(4,"The dimensionless exponent column is not primitive.");
    }
    if(exactProduct(field,dimensions,groups)!=ExactMatrix(dimensions.rows,groups.columns))
        throw Error(4,"The dimensionless exponents failed exact dimension balance.");

    auto report=exactMatrixRepresentation(context,field,groups);
    report["dimension_rank"]=reduced.pivots.size();
    report["groups"]=groups.columns;
    report["base_dimensions"]=dimensions.rows;
    report["quantities"]=dimensions.columns;
    report["basis_scope"]="rational_nullspace_with_primitive_integer_columns";
    return report;
}
