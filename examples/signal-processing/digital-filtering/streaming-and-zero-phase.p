% Processing blocks with the returned state is equivalent to filtering
% the complete observation in one call.
matrix b=[0.5,0.5];
matrix a=[1,-0.2];
matrix x=[1,2,3,4,5,6];
matrix all_samples=filter(b,a,x);
record first=filterstate(b,a,[1,2,3]);
record second=filterstate(b,a,[4,5,6],options(initial_state=first.final_state));
assert(norm(first.values-all_samples(1:3))<1e-12);
assert(norm(second.values-all_samples(4:6))<1e-12);

% Forward/reverse filtering has zero phase on the interior of a signal.
% The simple unit-gain two-tap FIR preserves a constant signal, including its ends.
matrix constant=ones(1,20);
matrix smoothed=filtfilt(b,[1],constant);
assert(norm(smoothed-constant)<1e-12);
display("Final streaming state",second.final_state);
