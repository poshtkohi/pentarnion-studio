syms x y mu real;
record proof=sympoly("certify_planar_hopf",
    [mu*x-y-(x^2+y^2)*x;x+mu*y-(x^2+y^2)*y],[x;y],
    options(parameter=mu,point=symexactmatrix("[0;0]"),parameter_value=0));
assert(proof.hopf_certified==1);
record retained=options(certificate=proof,assumption=sympredicate("gt",mu));
savearchive("hopf-certificate.archive.json",retained,options(name="Exact planar Hopf",overwrite=1));

record restored=loadarchive("hopf-certificate.archive.json",retained);
assert(restored.certificate.verification==proof.verification);
assert(restored.certificate.coverage==proof.coverage);
assert(restored.certificate.data==proof.data);
assert(restored.certificate.input_graph==proof.input_graph);
assert(symzero(restored.certificate.value(1,3)+1)=="proved");
assert(symtruth(restored.assumption,options(mu=1))=="true");
record rerun=replayexperiment("hopf-certificate.archive.json",options(output_directory="hopf-proof-replay"));
assert(rerun.ok==1);
