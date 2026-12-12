import Golden
open PentarnionProof

theorem missingCoverage : Statement .quaternion assoc :=
  certify .quaternion assoc (by decide)

