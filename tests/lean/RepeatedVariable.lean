import Golden
open PentarnionProof

def repeated : Polynomial 3 :=
  [(1, .mul (.mul (.var 0) (.var 0)) (.var 2)),
   (-1, .mul (.mul (.var 0) (.var 0)) (.var 2))]
example : multilinearCheck repeated = false := by decide +kernel
theorem repeatedIdentity : Statement .quaternion repeated :=
  certify .quaternion repeated (by decide +kernel) (by decide +kernel)

