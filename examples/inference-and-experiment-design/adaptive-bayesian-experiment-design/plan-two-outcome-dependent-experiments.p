% Six equally probable models and three binary experiments.
matrix prior=[1;1;1;1;1;1];
matrix likelihoods=[1,0,1,0,1,0;
                    0,1,1,0,1,0;
                    0,1,0,1,1,0;
                    0,1,0,1,0,1;
                    0,1,0,1,0,1;
                    0,1,0,1,0,1];
record greedy=bayes_design(prior,likelihoods,2);
record plan=bayes_adaptive_design(prior,likelihoods,2,2);
assert(greedy.best_index==3 && plan.best_index==2);
assert(abs(plan.expected_entropy-log(3)/2)<1e-12);
assert(plan.node_count==7 && plan.policy(2,4)==1 && plan.policy(5,4)==3);
display("Adaptive decision policy",plan.policy);
