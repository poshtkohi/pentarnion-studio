% On the supplied polynomial solution x(t)=t, certify all history-knot events.
syms t y real;
symbolic trajectory=t;
symbolic grazing=symsubs(t+1+(y-1/5)^2,y,trajectory);
symbolic crossings=symsubs(t+1+(y-1/4)^2-1/64,y,trajectory);
symbolic continuous=t+1;
symbolic boundary=t+1+t*(t-1/2);
record certified=sympoly("certified_delay_events",[grazing;crossings;continuous;boundary],t,
    options(lower=0,upper=rational("1/2"),sources=symexactmatrix("[-1;-3]"),bits=36));
assert(certified.execution=="completed" && certified.has_value==1);
assert(certified.event_count==5 && certified.continuous_contact_count==1);
assert(certified.ordering_groups==5 && certified.overlap_groups==0 && certified.invalid_lag_count==0);
% The first and last roots are exact interval endpoints and show one-sided signs.
assert(symzero(certified.value(1,3))=="proved" && symzero(certified.value(1,4))=="proved");
assert(symzero(certified.value(1,6))=="proved" && symnumeric(certified.value(1,7))==1);
assert(symzero(certified.value(5,3)-1/2)=="proved" && symzero(certified.value(5,4)-1/2)=="proved");
assert(symnumeric(certified.value(5,6))==1 && symzero(certified.value(5,7))=="proved");
% An increasing crossing, a grazing maximum, and a decreasing crossing.
assert(symnumeric(certified.value(2,6))==-1 && symnumeric(certified.value(2,7))==1);
assert(symnumeric(certified.value(3,5))==2 && symnumeric(certified.value(3,6))==-1 && symnumeric(certified.value(3,7))==-1);
assert(symnumeric(certified.value(4,6))==1 && symnumeric(certified.value(4,7))==-1);
assert(abs(symnumeric(certified.value(3,3))-.2)<1e-10 && abs(symnumeric(certified.value(3,4))-.2)<1e-10);
mathdisplay(certified.value);

% Two distinct grazing times whose coarse enclosures do not establish their order.
record joint=sympoly("certified_delay_events",[t+1+(t-1/3)^2;t+1+(t-17/52)^2],t,
    options(lower=0,upper=rational("1/2"),sources=-1,bits=1));
assert(joint.event_count==2 && joint.ordering_groups==1 && joint.overlap_groups==1);

% Zero lag at an interior point invalidates the whole lag certificate.
record invalid_lag=sympoly("certified_delay_events",t^2,t,options(lower=-1,upper=1,sources=-1));
assert(invalid_lag.verification=="strict_lag_positivity_failed" && invalid_lag.invalid_lag_count==1);
record clear_interval=sympoly("certified_delay_events",t+2,t,options(lower=0,upper=1,sources=-1));
assert(clear_interval.has_value==1 && clear_interval.event_count==0 && clear_interval.continuous_contact_count==0);
