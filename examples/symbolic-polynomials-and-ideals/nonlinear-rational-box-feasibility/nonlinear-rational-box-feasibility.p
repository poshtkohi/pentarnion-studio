% Compare a certified box exclusion, an exact witness and unresolved equality.
use_algebra("A_gamma",gamma=1);
syms x y real;
record domain=options(x=options(lower=0,upper=1),y=options(lower=-1,upper=1));
record impossible=sympredicate("le",x^2-x+y^2+symexact("1/3"));
record exclusion=symfeasible(impossible,options(),options(box=domain,max_boxes=128));
assert(exclusion.status=="contradictory" && exclusion.evidence=="exact_rational_box_exclusion");
assert(exclusion.unresolved_cells==0 && exclusion.cells>1);
display(exclusion.text);

record small_region=sympredicate("lt",x^2+y^2-symexact("1/20"));
record witness_report=symfeasible(small_region,options(),options(box=domain,max_boxes=128));
assert(witness_report.status=="feasible" && witness_report.witness_kind=="rational_tuple");
display(witness_report.witness);

record irr_root=sympredicate("and",sympredicate("eq",x^2,2),sympredicate("eq",y));
record search_box=options(x=options(lower=1,upper=2),y=options(lower=-1,upper=1));
record limited=symfeasible(irr_root,options(),options(box=search_box,max_boxes=4,max_depth=6));
assert(limited.status=="unknown" && limited.unresolved_cells>0);
display(limited.text);
