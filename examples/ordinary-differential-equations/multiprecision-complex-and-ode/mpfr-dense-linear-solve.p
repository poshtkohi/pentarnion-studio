% Both matrices retain exact source digits.
symbolic_matrix coefficient_matrix=symexact([1,1;1,1+1e-45]);
symbolic_matrix right_hand_side=symexact([3;3+2e-45]);
record coarse=mplinsolve(coefficient_matrix,right_hand_side,30);
assert(coarse.outcome=="singular_at_working_precision");
record refined=mplinsolve(coefficient_matrix,right_hand_side,100);
assert(refined.outcome=="solved");
assert(abs(evalf(vpa(refined.value(1,1)-1,100)))<2e-54);
assert(abs(evalf(vpa(refined.value(2,1)-2,100)))<2e-54);
assert(abs(evalf(vpa(refined.condition_estimate_inf*symexact("1e-45"),100))-4)<1e-12);
display(refined.text);
mathdisplay(refined.value);
mathdisplay(refined.condition_estimate_inf);
mathdisplay(refined.input_residual_inf);
