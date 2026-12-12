-- Studio ordered claim 871f12cc0238292c732ac1726d03d4799382d7464d0ec432cf245bc359746d94
-- (1)*((x*y)*z)+(-1)*(x*(y*z))+(1)*((x*z)*y)+(-1)*(x*(z*y))+(1)*((y*x)*z)+(-1)*(y*(x*z))+(1)*((y*z)*x)+(-1)*(y*(z*x))+(1)*((z*x)*y)+(-1)*(z*(x*y))+(1)*((z*y)*x)+(-1)*(z*(y*x)) = 0
import PentarnionProof
open PentarnionProof
set_option maxRecDepth 50000
set_option maxHeartbeats 12000000

def claimPolynomial : Polynomial 3 := [((1 : ℚ), (.mul (.mul (.var 0) (.var 1)) (.var 2))),
  ((-1 : ℚ), (.mul (.var 0) (.mul (.var 1) (.var 2)))),
  ((1 : ℚ), (.mul (.mul (.var 0) (.var 2)) (.var 1))),
  ((-1 : ℚ), (.mul (.var 0) (.mul (.var 2) (.var 1)))),
  ((1 : ℚ), (.mul (.mul (.var 1) (.var 0)) (.var 2))),
  ((-1 : ℚ), (.mul (.var 1) (.mul (.var 0) (.var 2)))),
  ((1 : ℚ), (.mul (.mul (.var 1) (.var 2)) (.var 0))),
  ((-1 : ℚ), (.mul (.var 1) (.mul (.var 2) (.var 0)))),
  ((1 : ℚ), (.mul (.mul (.var 2) (.var 0)) (.var 1))),
  ((-1 : ℚ), (.mul (.var 2) (.mul (.var 0) (.var 1)))),
  ((1 : ℚ), (.mul (.mul (.var 2) (.var 1)) (.var 0))),
  ((-1 : ℚ), (.mul (.var 2) (.mul (.var 1) (.var 0))))]

theorem checkedClaim : Statement .pentarnionGamma1 claimPolynomial :=
  certify .pentarnionGamma1 claimPolynomial (by decide +kernel) (by decide +kernel)
#studio_audit checkedClaim : Statement (n := 3) .pentarnionGamma1 [((1 : ℚ), (.mul (.mul (.var 0) (.var 1)) (.var 2))),
  ((-1 : ℚ), (.mul (.var 0) (.mul (.var 1) (.var 2)))),
  ((1 : ℚ), (.mul (.mul (.var 0) (.var 2)) (.var 1))),
  ((-1 : ℚ), (.mul (.var 0) (.mul (.var 2) (.var 1)))),
  ((1 : ℚ), (.mul (.mul (.var 1) (.var 0)) (.var 2))),
  ((-1 : ℚ), (.mul (.var 1) (.mul (.var 0) (.var 2)))),
  ((1 : ℚ), (.mul (.mul (.var 1) (.var 2)) (.var 0))),
  ((-1 : ℚ), (.mul (.var 1) (.mul (.var 2) (.var 0)))),
  ((1 : ℚ), (.mul (.mul (.var 2) (.var 0)) (.var 1))),
  ((-1 : ℚ), (.mul (.var 2) (.mul (.var 0) (.var 1)))),
  ((1 : ℚ), (.mul (.mul (.var 2) (.var 1)) (.var 0))),
  ((-1 : ℚ), (.mul (.var 2) (.mul (.var 1) (.var 0))))]
