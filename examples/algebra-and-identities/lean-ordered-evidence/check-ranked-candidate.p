% The sample was checked in the ML example. To replay a new result, use its
% ranked.evidence.json path. Replay works without ML.
record candidate=identity_load("sample-ranked.evidence.json");
record checked=lean_check(candidate);
display("Claim",candidate.claim_id);
display("Native evidence",candidate.status,candidate.reason);
display("Lean replay",checked.status,checked.polarity,checked.assumptions);
if (checked.status!="lean_checked") { display(checked.diagnostics); }

