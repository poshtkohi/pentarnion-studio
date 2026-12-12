import Mathlib.LinearAlgebra.Multilinear.Basis
import PentarnionProof

-- The staged image supplies the elaborator, mathlib tactics, real field facts,
-- and the compiled Studio support module without Lake or a cache.
example : (1 : ℝ) + 1 = 2 := by norm_num

