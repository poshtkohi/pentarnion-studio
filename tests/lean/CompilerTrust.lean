import Golden
open PentarnionProof

theorem compiledProof : (9 : Nat) * 9 = 81 := by native_decide
#studio_audit compiledProof : (9 : Nat) * 9 = 81

