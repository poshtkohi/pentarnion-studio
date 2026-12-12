import Golden
open PentarnionProof

example : exactResidual .quaternion commuted (basisTuple 0 0 0) 0 = eqRat 0 := by
  decide +kernel
theorem zeroWitness : ¬ Statement .quaternion commuted :=
  refute .quaternion commuted (basisTuple 0 0 0) 0 (by decide +kernel)

