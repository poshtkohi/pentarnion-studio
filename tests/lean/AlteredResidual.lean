import Golden
open PentarnionProof

example : matchingResidual .quaternion commuted (basisTuple 1 2 0) (fun _ => (0,0)) = false := by
  decide +kernel
theorem stale : exactResidual .quaternion commuted (basisTuple 1 2 0) = (fun _ => (0,0)) :=
  verifyResidual .quaternion commuted (basisTuple 1 2 0) (fun _ => (0,0)) (by decide +kernel)

