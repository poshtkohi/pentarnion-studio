% Replays an independent exact record with the optional Lean toolbox.
% The native fixtures and readable exports are available with Lean absent.
record hp=identity_fixture("quaternion","associator");
record hn=identity_fixture("quaternion","commutator");
record pp=identity_fixture("A_gamma_v1","polarization");
record pn=identity_fixture("A_gamma_v1","associator");
assert(hp.status=="proven" && hp.basis_tuples==64);
assert(hn.status=="disproved" && hn.witness=="[2,3,1]");
assert(pp.status=="proven" && pp.basis_tuples==125);
assert(pn.status=="disproved" && pn.witness=="[2,3,3]");
record limited=identity_verify(pp,options(tuple_limit=4));
assert(limited.status=="unresolved");
identity_save(pp,"pentarnion-polarization.evidence.json");
identity_save(pn,"pentarnion-nonassociativity.evidence.json");
record imported=identity_load("pentarnion-polarization.evidence.json");
assert(imported.recomputed_here==0 && pp.recomputed_here==1);
record export_result=lean_export(imported,"PentarnionPolarization.lean");
display("Generated Lean source",export_result.path);

record toolbox=lean_info();
display("Lean toolbox",toolbox.status);
if (toolbox.usable) {
    record first=lean_check(hp);
    record second=lean_check(hn);
    record third=lean_check(imported,options(output="pentarnion-polarization.replay.json"));
    record fourth=lean_check(pn);
    assert(first.status=="lean_checked" && second.status=="lean_checked");
    assert(third.status=="lean_checked" && fourth.status=="lean_checked");
    display("Quaternion checks",first.polarity,second.polarity);
    display("Pentarnion checks",third.polarity,fourth.polarity);
} else {
    display("Native proof remains",imported.status);
}

