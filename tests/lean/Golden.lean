import PentarnionProof
open PentarnionProof

set_option maxHeartbeats 12000000
set_option maxRecDepth 50000

def assoc : Polynomial 3 := [
    (1, ((.mul (.mul (.var 0) (.var 1)) (.var 2)))),
    ((-1 : ℚ), ((.mul (.var 0) (.mul (.var 1) (.var 2)))))]

theorem quaternionAssociativity : Statement .quaternion assoc :=
  certify .quaternion assoc (by decide +kernel) (by decide +kernel)

-- Authored directly from the two bracketings over real quaternion coordinates.
#studio_audit quaternionAssociativity :
  ∀ z : Fin 3 → (Fin 4 → ℝ),
    ((1 : ℚ) : ℝ) • product .quaternion (product .quaternion (z 0) (z 1)) (z 2) +
      (((-1 : ℚ) : ℝ) • product .quaternion (z 0) (product .quaternion (z 1) (z 2)) + 0) = 0

def commuted : Polynomial 3 := [
    (1, ((.mul (.mul (.var 0) (.var 1)) (.var 2)))),
    ((-1 : ℚ), ((.mul (.mul (.var 1) (.var 0)) (.var 2))))]

def quaternionReported : ExactVec .quaternion :=
  fun k => if k.val = 3 then (2, 0) else (0, 0)

theorem quaternionOrderWitness :
    exactResidual .quaternion commuted (basisTuple 1 2 0) = quaternionReported :=
  verifyResidual .quaternion commuted (basisTuple 1 2 0) quaternionReported (by decide +kernel)

#studio_audit quaternionOrderWitness :
    exactResidual .quaternion commuted (basisTuple 1 2 0) = quaternionReported

theorem quaternionOrder : ¬ Statement .quaternion commuted :=
  refute .quaternion commuted (basisTuple 1 2 0) 3 (by decide +kernel)

#studio_audit quaternionOrder : ¬ Statement (n := 3) .quaternion [
    (1, ((.mul (.mul (.var 0) (.var 1)) (.var 2)))),
    ((-1 : ℚ), ((.mul (.mul (.var 1) (.var 0)) (.var 2))))]

def pentarnionReported : ExactVec .pentarnionGamma1 :=
  fun k => match k.val with
    | 1 => (1, 0)
    | 3 => (1 / 2, 0)
    | 4 => (-1 / 2, 0)
    | _ => (0, 0)

theorem pentarnionAssociationWitness :
    exactResidual .pentarnionGamma1 assoc (basisTuple 1 2 2) = pentarnionReported :=
  verifyResidual .pentarnionGamma1 assoc (basisTuple 1 2 2) pentarnionReported (by decide +kernel)

#studio_audit pentarnionAssociationWitness :
    exactResidual .pentarnionGamma1 assoc (basisTuple 1 2 2) = pentarnionReported

theorem pentarnionAssociation : ¬ Statement .pentarnionGamma1 assoc :=
  refute .pentarnionGamma1 assoc (basisTuple 1 2 2) 1 (by decide +kernel)

#studio_audit pentarnionAssociation : ¬ Statement (n := 3) .pentarnionGamma1 [
    (1, ((.mul (.mul (.var 0) (.var 1)) (.var 2)))),
    ((-1 : ℚ), ((.mul (.var 0) (.mul (.var 1) (.var 2)))))]

def polar : Polynomial 3 := [
    (1, ((.mul (.mul (.var 0) (.var 1)) (.var 2)))),
    ((-1 : ℚ), ((.mul (.var 0) (.mul (.var 1) (.var 2))))),
    (1, ((.mul (.mul (.var 0) (.var 2)) (.var 1)))),
    ((-1 : ℚ), ((.mul (.var 0) (.mul (.var 2) (.var 1))))),
    (1, ((.mul (.mul (.var 1) (.var 0)) (.var 2)))),
    ((-1 : ℚ), ((.mul (.var 1) (.mul (.var 0) (.var 2))))),
    (1, ((.mul (.mul (.var 1) (.var 2)) (.var 0)))),
    ((-1 : ℚ), ((.mul (.var 1) (.mul (.var 2) (.var 0))))),
    (1, ((.mul (.mul (.var 2) (.var 0)) (.var 1)))),
    ((-1 : ℚ), ((.mul (.var 2) (.mul (.var 0) (.var 1))))),
    (1, ((.mul (.mul (.var 2) (.var 1)) (.var 0)))),
    ((-1 : ℚ), ((.mul (.var 2) (.mul (.var 1) (.var 0)))))]

theorem polarizedPowerAssociation : Statement .pentarnionGamma1 polar :=
  certify .pentarnionGamma1 polar (by decide +kernel) (by decide +kernel)

#studio_audit polarizedPowerAssociation : Statement (n := 3) .pentarnionGamma1 [
    (1, ((.mul (.mul (.var 0) (.var 1)) (.var 2)))),
    ((-1 : ℚ), ((.mul (.var 0) (.mul (.var 1) (.var 2))))),
    (1, ((.mul (.mul (.var 0) (.var 2)) (.var 1)))),
    ((-1 : ℚ), ((.mul (.var 0) (.mul (.var 2) (.var 1))))),
    (1, ((.mul (.mul (.var 1) (.var 0)) (.var 2)))),
    ((-1 : ℚ), ((.mul (.var 1) (.mul (.var 0) (.var 2))))),
    (1, ((.mul (.mul (.var 1) (.var 2)) (.var 0)))),
    ((-1 : ℚ), ((.mul (.var 1) (.mul (.var 2) (.var 0))))),
    (1, ((.mul (.mul (.var 2) (.var 0)) (.var 1)))),
    ((-1 : ℚ), ((.mul (.var 2) (.mul (.var 0) (.var 1))))),
    (1, ((.mul (.mul (.var 2) (.var 1)) (.var 0)))),
    ((-1 : ℚ), ((.mul (.var 2) (.mul (.var 1) (.var 0)))))]

