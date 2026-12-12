import Golden
open PentarnionProof

axiom trustedByNobody : Statement .quaternion assoc
theorem custom : Statement .quaternion assoc := trustedByNobody
#studio_audit custom : Statement .quaternion assoc

