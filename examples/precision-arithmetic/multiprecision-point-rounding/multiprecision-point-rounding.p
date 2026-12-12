% Compare directed rounding without passing through a binary64 calculation.
syms x real;
symbolic lower=vpa("1/3",5,"down");
symbolic upper=vpa(x,5,options(x="1/3"),"up");
symbolic width=vpa(upper-lower,60);
assert(evalf(width)>0);
symbolic signed_zero=vpa("-1/3",5,"toward_zero");
assert(evalf(vpa(signed_zero+lower,60))==0);
real stored=0.1;
symbolic promoted=vpa(stored,70);
symbolic decimal=vpa("0.1",70);
symbolic difference=vpa(promoted-decimal,65);
assert(evalf(difference)>0);
mathdisplay(width);
mathdisplay(difference);
