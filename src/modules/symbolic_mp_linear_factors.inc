// Shared MPFR complete-pivot factorization and diagnostics.
void mpMatrixNorm(mpfr_ptr result,const MpOdeVector& matrix,std::size_t rows,std::size_t columns) {
    const auto bits=static_cast<unsigned>(mpfr_get_prec(result));
    MpFloat rowSum(bits),part(bits);
    mpfr_set_zero(result,1);
    for(std::size_t i=0;i<rows;++i) {
        mpfr_set_zero(rowSum.value,1);
        for(std::size_t j=0;j<columns;++j) {
            mpfr_abs(part.value,matrix[i*columns+j].value,rounding);
            mpfr_add(rowSum.value,rowSum.value,part.value,rounding);
        }
        mpfr_max(result,result,rowSum.value,rounding);
    }
}

void mpLinearDefect(ScalarContext& context,mpfr_ptr result,
    const MpOdeVector& left,const MpOdeVector& right,const MpOdeVector& expected,
    std::size_t rows,std::size_t rhsWidth) {
    const auto bits=static_cast<unsigned>(mpfr_get_prec(result));
    MpFloat entry(bits),part(bits),rowSum(bits);
    mpfr_set_zero(result,1);
    for(std::size_t i=0;i<rows;++i) {
        context.tick(rows*rhsWidth*(1+bits/128));
        mpfr_set_zero(rowSum.value,1);
        for(std::size_t j=0;j<rhsWidth;++j) {
            mpfr_set(entry.value,expected[i*rhsWidth+j].value,rounding);
            for(std::size_t k=0;k<rows;++k) {
                mpfr_mul(part.value,left[i*rows+k].value,right[k*rhsWidth+j].value,rounding);
                mpfr_sub(entry.value,entry.value,part.value,rounding);
            }
            mpfr_abs(entry.value,entry.value,rounding);
            mpfr_add(rowSum.value,rowSum.value,entry.value,rounding);
        }
        mpfr_max(result,result,rowSum.value,rounding);
    }
    validatePoint(result);
}

void mpLinearRankThreshold(mpfr_ptr threshold,mpfr_ptr roundoff,mpfr_srcptr scale,
                           unsigned bits,std::size_t rows) {
    mpfr_set_ui_2exp(roundoff,1,1-static_cast<long>(bits),rounding);
    mpfr_mul(threshold,roundoff,scale,rounding);
    mpfr_mul_ui(threshold,threshold,rows,rounding);
}

class MpLinearFactors {
public:
    MpLinearFactors(std::size_t width,unsigned bits)
        : values(mpOdeVector(width*width,bits)),rowOrder(width),columnOrder(width),
          width_(width),bits_(bits),work_(mpOdeVector(width,bits)),term_(bits) {
        reset();
    }

    void reset() {
        nonzeroPivots=numericalRank=0;
        for(std::size_t i=0;i<width_;++i)rowOrder[i]=columnOrder[i]=i;
    }

    void factor(ScalarContext& context,mpfr_srcptr tolerance) {
        for(std::size_t k=0;k<width_;++k) {
            context.tick((width_-k)*(width_-k)*(1+bits_/128));
            std::size_t pivotRow=k,pivotColumn=k;
            for(std::size_t i=k;i<width_;++i) {
                for(std::size_t j=k;j<width_;++j) {
                    if(mpfr_cmpabs(at(i,j),at(pivotRow,pivotColumn))>0) {
                        pivotRow=i;
                        pivotColumn=j;
                    }
                }
            }
            if(mpfr_zero_p(at(pivotRow,pivotColumn)))return;
            if(pivotRow!=k) {
                std::swap(rowOrder[k],rowOrder[pivotRow]);
                for(std::size_t j=0;j<width_;++j)mpfr_swap(at(k,j),at(pivotRow,j));
            }
            if(pivotColumn!=k) {
                std::swap(columnOrder[k],columnOrder[pivotColumn]);
                for(std::size_t i=0;i<width_;++i)mpfr_swap(at(i,k),at(i,pivotColumn));
            }
            ++nonzeroPivots;
            if(mpfr_cmpabs(at(k,k),tolerance)>0)++numericalRank;
            for(std::size_t i=k+1;i<width_;++i) {
                mpfr_div(at(i,k),at(i,k),at(k,k),rounding);
                for(std::size_t j=k+1;j<width_;++j) {
                    mpfr_mul(term_.value,at(i,k),at(k,j),rounding);
                    mpfr_sub(at(i,j),at(i,j),term_.value,rounding);
                    validatePoint(at(i,j));
                }
            }
        }
    }

    void solve(ScalarContext& context,const MpOdeVector& rhs,std::size_t rhsWidth,MpOdeVector& output) {
        for(std::size_t column=0;column<rhsWidth;++column) {
            context.tick(width_*width_*(1+bits_/128));
            for(std::size_t i=0;i<width_;++i) {
                mpfr_set(work_[i].value,rhs[rowOrder[i]*rhsWidth+column].value,rounding);
                for(std::size_t k=0;k<i;++k)subtractTerm(i,k);
            }
            for(std::size_t i=width_;i--!=0;) {
                for(std::size_t k=i+1;k<width_;++k)subtractTerm(i,k);
                mpfr_div(work_[i].value,work_[i].value,at(i,i),rounding);
                validatePoint(work_[i].value);
                mpfr_set(output[columnOrder[i]*rhsWidth+column].value,work_[i].value,rounding);
            }
        }
    }

    MpOdeVector values;
    std::vector<std::size_t> rowOrder,columnOrder;
    std::size_t nonzeroPivots=0,numericalRank=0;

private:
    mpfr_ptr at(std::size_t row,std::size_t col) { return values[row*width_+col].value; }

    void subtractTerm(std::size_t row,std::size_t column) {
        mpfr_mul(term_.value,at(row,column),work_[column].value,rounding);
        mpfr_sub(work_[row].value,work_[row].value,term_.value,rounding);
    }

    std::size_t width_;
    unsigned bits_;
    MpOdeVector work_;
    MpFloat term_;
};
