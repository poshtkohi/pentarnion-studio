import Golden
open PentarnionProof

def reversed : Polynomial 3 :=
  [(1, .mul (.var 0) (.mul (.var 1) (.var 2))),
   (-1, .mul (.mul (.var 0) (.var 1)) (.var 2))]
#studio_audit quaternionAssociativity : Statement .quaternion reversed

