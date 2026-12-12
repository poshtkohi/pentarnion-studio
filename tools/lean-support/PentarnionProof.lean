import Mathlib.LinearAlgebra.Multilinear.Basis
import Mathlib.LinearAlgebra.StdBasis
import Mathlib.NumberTheory.Real.Irrational
import Mathlib.Data.Rat.BigOperators
import Mathlib.Tactic.FinCases
import Mathlib.Tactic.NormNum
import Mathlib.Tactic.Ring
import Mathlib.Tactic.Linarith
import Lean.Elab.Term
import Lean.Util.CollectAxioms

/-!
# Studio ordered polynomial certificates

The two tables below define bilinear products on real coordinate spaces. Exact
certificate arithmetic uses rational pairs (a,b) representing a + b√2. The
proof of soundness of the basis test relates that computation to the real
product and derives multilinearity separately for every ordered word.
-/

namespace PentarnionProof

open scoped BigOperators

inductive Target
  | quaternion
  | pentarnionGamma1
  deriving DecidableEq

abbrev Target.dim : Target → Nat
  | .quaternion => 4
  | .pentarnionGamma1 => 5

abbrev Exact := ℚ × ℚ
abbrev ExactVec (t : Target) := Fin t.dim → Exact
abbrev RealVec (t : Target) := Fin t.dim → ℝ

def eqRat (a : ℚ) : Exact := (a, 0)
def eqNeg (a : Exact) : Exact := (-a.1, -a.2)

private def eqAddRaw (a b : Exact) : Exact := (a.1 + b.1, a.2 + b.2)

def eqAdd (a b : Exact) : Exact :=
  if a = eqRat 0 then b else if b = eqRat 0 then a else eqAddRaw a b

private theorem eqAdd_eq_raw (a b : Exact) : eqAdd a b = eqAddRaw a b := by
  unfold eqAdd
  split_ifs <;> simp [*, eqAddRaw, eqRat]

private def eqMulRaw (a b : Exact) : Exact :=
  (a.1 * b.1 + 2 * a.2 * b.2, a.1 * b.2 + a.2 * b.1)

def eqMul (a b : Exact) : Exact :=
  if a = eqRat 0 then eqRat 0
  else if b = eqRat 0 then eqRat 0
  else if a = eqRat 1 then b
  else if b = eqRat 1 then a
  else if a = eqRat (-1) then eqNeg b
  else if b = eqRat (-1) then eqNeg a
  else eqMulRaw a b

private theorem eqMul_eq_raw (a b : Exact) : eqMul a b = eqMulRaw a b := by
  unfold eqMul
  split_ifs <;> simp [*, eqMulRaw, eqRat, eqNeg]

def eqSum {n : Nat} (f : Fin n → Exact) : Exact :=
  (List.finRange n).foldr (fun i acc => eqAdd (f i) acc) (eqRat 0)

private theorem foldr_projections {n : Nat} (items : List (Fin n)) (f : Fin n → Exact) :
    items.foldr (fun i acc => eqAdd (f i) acc) (eqRat 0) =
      ((items.map (fun i => (f i).1)).sum, (items.map (fun i => (f i).2)).sum) := by
  induction items with
  | nil => rfl
  | cons a tail ih =>
    rw [List.foldr_cons, ih, eqAdd_eq_raw]
    rfl

private theorem eqSum_eq_finset {n : Nat} (f : Fin n → Exact) :
    eqSum f = (∑ i, (f i).1, ∑ i, (f i).2) := by
  rw [eqSum, foldr_projections]
  simp only [← List.sum_toFinset _ (List.nodup_finRange _), List.toFinset_finRange]

noncomputable def embed (a : Exact) : ℝ :=
  (a.1 : ℝ) + (a.2 : ℝ) * Real.sqrt 2

@[simp] theorem embedRat (a : ℚ) : embed (eqRat a) = (a : ℝ) := by
  simp [embed, eqRat]

@[simp] theorem embedAdd (a b : Exact) : embed (eqAdd a b) = embed a + embed b := by
  simp [embed, eqAdd_eq_raw, eqAddRaw]
  ring

@[simp] theorem embedMul (a b : Exact) : embed (eqMul a b) = embed a * embed b := by
  have hs : Real.sqrt (2 : ℝ) * Real.sqrt 2 = 2 :=
    Real.mul_self_sqrt (by norm_num)
  simp only [embed, eqMul_eq_raw, eqMulRaw, Rat.cast_add, Rat.cast_mul, Rat.cast_ofNat]
  calc
    _ = (a.1 : ℝ) * (b.1 : ℝ) + (a.2 : ℝ) * (b.2 : ℝ) *
          (Real.sqrt 2 * Real.sqrt 2) +
          (((a.1 : ℝ) * (b.2 : ℝ)) + (a.2 : ℝ) * (b.1 : ℝ)) * Real.sqrt 2 := by
      rw [hs]
      ring
    _ = _ := by ring

@[simp] theorem embedSum {n : Nat} (f : Fin n → Exact) :
    embed (eqSum f) = ∑ i, embed (f i) := by
  simp only [embed, eqSum_eq_finset, Rat.cast_sum, Finset.sum_add_distrib, Finset.sum_mul]

theorem embedNeZero (a : Exact) (h : a ≠ eqRat 0) : embed a ≠ 0 := by
  intro hz
  unfold embed at hz
  by_cases hb : a.2 = 0
  · have hr : (a.1 : ℝ) = 0 := by simpa [hb] using hz
    have hq : a.1 = 0 := by exact_mod_cast hr
    exact h (Prod.ext hq hb)
  · have hr : (a.2 : ℝ) ≠ 0 := by exact_mod_cast hb
    apply irrational_sqrt_two.ne_rat (-a.1 / a.2)
    push_cast
    apply (eq_div_iff hr).2
    linarith

private def atCoord (i position : Nat) (a : Exact) : Exact :=
  if i = position then a else eqRat 0

private def forwardQuaternion (i j k : Nat) : Exact :=
  match i, j with
  | 1, 2 => atCoord k 3 (eqRat 1)
  | 1, 3 => atCoord k 2 (eqRat (-1))
  | 2, 3 => atCoord k 1 (eqRat 1)
  | _, _ => eqRat 0

private def forwardPentarnion (i j k : Nat) : Exact :=
  -- sqrt(2)/2 = 1/sqrt(2). The scalar coordinate is index zero.
  let h : Exact := (0, 1 / 2)
  let mh : Exact := (0, -1 / 2)
  match i, j with
  | 1, 2 => if k = 3 ∨ k = 4 then h else eqRat 0
  | 1, 3 => if k = 2 ∨ k = 4 then mh else eqRat 0
  | 1, 4 => if k = 2 ∨ k = 3 then mh else eqRat 0
  | 2, 3 => if k = 1 ∨ k = 4 then h else eqRat 0
  | 2, 4 => if k = 1 ∨ k = 3 then mh else eqRat 0
  | 3, 4 => if k = 1 ∨ k = 2 then mh else eqRat 0
  | _, _ => eqRat 0

/-- Coefficients of the two frozen tables in the orders (1,i,j,k) and (1,i,j,k,ell). -/
def coefficient (t : Target) (i j k : Fin t.dim) : Exact :=
  if i.val = 0 then atCoord k.val j.val (eqRat 1)
  else if j.val = 0 then atCoord k.val i.val (eqRat 1)
  else if i = j then atCoord k.val 0 (eqRat (-1))
  else
    let forward := match t with
      | .quaternion => forwardQuaternion
      | .pentarnionGamma1 => forwardPentarnion
    if i < j then forward i.val j.val k.val else eqNeg (forward j.val i.val k.val)

def exactBasis (t : Target) (i : Fin t.dim) : ExactVec t :=
  fun j => if j = i then eqRat 1 else eqRat 0

noncomputable def basis (t : Target) (i : Fin t.dim) : RealVec t :=
  Pi.basisFun ℝ (Fin t.dim) i

@[simp] theorem embedBasis (t : Target) (i j : Fin t.dim) :
    embed (exactBasis t i j) = basis t i j := by
  by_cases h : i = j
  · subst j
    simp [exactBasis, basis]
  · simp [exactBasis, basis, Ne.symm h]

def exactProduct (t : Target) (a b : ExactVec t) : ExactVec t :=
  fun k => eqSum fun i => eqSum fun j =>
    eqMul (eqMul (coefficient t i j k) (a i)) (b j)

noncomputable def product (t : Target) (a b : RealVec t) : RealVec t :=
  fun k => ∑ i, ∑ j, embed (coefficient t i j k) * a i * b j

@[simp] theorem embedProduct (t : Target) (a b : ExactVec t) (k : Fin t.dim) :
    embed (exactProduct t a b k) =
      product t (fun i => embed (a i)) (fun i => embed (b i)) k := by
  simp [exactProduct, product]

private theorem productAddLeft (t : Target) (a b c : RealVec t) :
    product t (a + b) c = product t a c + product t b c := by
  funext k
  simp only [product, Pi.add_apply, mul_add, add_mul, Finset.sum_add_distrib]

private theorem productAddRight (t : Target) (a b c : RealVec t) :
    product t a (b + c) = product t a b + product t a c := by
  funext k
  simp only [product, Pi.add_apply, mul_add, Finset.sum_add_distrib]

private theorem productSmulLeft (t : Target) (r : ℝ) (a b : RealVec t) :
    product t (r • a) b = r • product t a b := by
  funext k
  simp only [product, Pi.smul_apply, smul_eq_mul, Finset.mul_sum]
  apply Finset.sum_congr rfl
  intro i _
  apply Finset.sum_congr rfl
  intro j _
  ring

private theorem productSmulRight (t : Target) (r : ℝ) (a b : RealVec t) :
    product t a (r • b) = r • product t a b := by
  funext k
  simp only [product, Pi.smul_apply, smul_eq_mul, Finset.mul_sum]
  apply Finset.sum_congr rfl
  intro i _
  apply Finset.sum_congr rfl
  intro j _
  ring

inductive Word (n : Nat)
  | var : Fin n → Word n
  | mul : Word n → Word n → Word n

abbrev Polynomial (n : Nat) := List (ℚ × Word n)

def Word.exact {n : Nat} (t : Target) (x : Fin n → ExactVec t) : Word n → ExactVec t
  | .var v => x v
  | .mul a b => exactProduct t (a.exact t x) (b.exact t x)

noncomputable def Word.eval {n : Nat} (t : Target) (x : Fin n → RealVec t) :
    Word n → RealVec t
  | .var v => x v
  | .mul a b => product t (a.eval t x) (b.eval t x)

@[simp] theorem Word.embedExact {n : Nat} (t : Target) (x : Fin n → ExactVec t)
    (w : Word n) (k : Fin t.dim) : embed (w.exact t x k) =
      w.eval t (fun v i => embed (x v i)) k := by
  induction w generalizing k with
  | var v => rfl
  | mul a b ha hb =>
      simp only [Word.exact, Word.eval, embedProduct]
      congr 1
      · funext i; exact ha i
      · funext i; exact hb i

def Word.occurrences {n : Nat} (v : Fin n) : Word n → Nat
  | .var w => if v = w then 1 else 0
  | .mul l r => l.occurrences v + r.occurrences v

private theorem Word.unchanged {n : Nat} [DecidableEq (Fin n)] (w : Word n) (t : Target)
    (x : Fin n → RealVec t) (v : Fin n) (a : RealVec t) (h : w.occurrences v = 0) :
    w.eval t (Function.update x v a) = w.eval t x := by
  induction w with
  | var u =>
      have hne : v ≠ u := by
        intro he
        simp [Word.occurrences, he] at h
      simp [Word.eval, Function.update_of_ne hne.symm]
  | mul l r hl hr =>
      simp only [Word.occurrences, Nat.add_eq_zero_iff] at h
      simp only [Word.eval, hl h.1, hr h.2]

private theorem Word.addOnce {n : Nat} [DecidableEq (Fin n)] (w : Word n) (t : Target)
    (x : Fin n → RealVec t) (v : Fin n) (a b : RealVec t) (h : w.occurrences v = 1) :
    w.eval t (Function.update x v (a + b)) =
      w.eval t (Function.update x v a) + w.eval t (Function.update x v b) := by
  induction w with
  | var u =>
      have he : v = u := by
        by_contra hne
        simp [Word.occurrences, hne] at h
      subst u
      simp [Word.eval]
  | mul l r hl hr =>
      simp only [Word.occurrences] at h
      by_cases hz : l.occurrences v = 0
      · have hone : r.occurrences v = 1 := by omega
        simp only [Word.eval, l.unchanged t x v _ hz, hr hone, productAddRight]
      · have hone : l.occurrences v = 1 := by omega
        have hz' : r.occurrences v = 0 := by omega
        simp only [Word.eval, r.unchanged t x v _ hz', hl hone, productAddLeft]

private theorem Word.smulOnce {n : Nat} [DecidableEq (Fin n)] (w : Word n) (t : Target)
    (x : Fin n → RealVec t) (v : Fin n) (r : ℝ) (a : RealVec t) (h : w.occurrences v = 1) :
    w.eval t (Function.update x v (r • a)) =
      r • w.eval t (Function.update x v a) := by
  induction w with
  | var u =>
      have he : v = u := by
        by_contra hne
        simp [Word.occurrences, hne] at h
      subst u
      simp [Word.eval]
  | mul l b hl hb =>
      simp only [Word.occurrences] at h
      by_cases hz : l.occurrences v = 0
      · have hone : b.occurrences v = 1 := by omega
        simp only [Word.eval, l.unchanged t x v _ hz, hb hone, productSmulRight]
      · have hone : l.occurrences v = 1 := by omega
        have hz' : b.occurrences v = 0 := by omega
        simp only [Word.eval, b.unchanged t x v _ hz', hl hone, productSmulLeft]

def evalExact {n : Nat} (t : Target) (x : Fin n → ExactVec t) :
    Polynomial n → ExactVec t
  | [] => fun _ => eqRat 0
  | (c, w) :: rest => fun i => eqAdd (eqMul (eqRat c) (w.exact t x i)) (evalExact t x rest i)

noncomputable def eval {n : Nat} (t : Target) (x : Fin n → RealVec t) :
    Polynomial n → RealVec t
  | [] => 0
  | (c, w) :: rest => (c : ℝ) • w.eval t x + eval t x rest

@[simp] theorem embedEval {n : Nat} (t : Target) (x : Fin n → ExactVec t)
    (p : Polynomial n) (k : Fin t.dim) : embed (evalExact t x p k) =
      eval t (fun v i => embed (x v i)) p k := by
  induction p with
  | nil => simp [evalExact, eval]
  | cons a p ih =>
      obtain ⟨c, w⟩ := a
      simp [evalExact, eval, smul_eq_mul, ih]

/-- The equation uses the ordered multiplication table, with quantification over real coordinates. -/
def Statement {n : Nat} (t : Target) (p : Polynomial n) : Prop :=
  ∀ x : Fin n → RealVec t, eval t x p = 0

private def polynomialIsMultilinear {n : Nat} (p : Polynomial n) : Prop :=
  ∀ term ∈ p, ∀ v, term.2.occurrences v = 1

private theorem onePerVariable {n : Nat} (p : Polynomial n)
    (h : p.all (fun term => (List.finRange n).all (fun v => term.2.occurrences v == 1)) = true) :
    polynomialIsMultilinear p := by
  intro term ht v
  have hterm := List.all_eq_true.mp h term ht
  simpa using List.all_eq_true.mp hterm v (by simp)

def multilinearCheck {n : Nat} (p : Polynomial n) : Bool :=
  p.all (fun term => (List.finRange n).all (fun v => term.2.occurrences v == 1))

private noncomputable def wordMap {n : Nat} (t : Target) (w : Word n)
    (h : ∀ v, w.occurrences v = 1) :
    MultilinearMap ℝ (fun _ : Fin n => RealVec t) (RealVec t) where
  toFun x := w.eval t x
  map_update_add' := by
    intro _ x v a b
    exact w.addOnce t x v a b (h v)
  map_update_smul' := by
    intro _ x v r a
    exact w.smulOnce t x v r a (h v)

private noncomputable def polynomialMap {n : Nat} (t : Target) :
    (p : Polynomial n) → polynomialIsMultilinear p →
      MultilinearMap ℝ (fun _ : Fin n => RealVec t) (RealVec t)
  | [], _ => 0
  | (c, w) :: rest, h =>
      (c : ℝ) • wordMap t w (h (c, w) (by simp)) +
        polynomialMap t rest (fun term ht => h term (by simp [ht]))

private theorem polynomialMapApply {n : Nat} (t : Target) (p : Polynomial n)
    (h : polynomialIsMultilinear p) (x : Fin n → RealVec t) :
    polynomialMap t p h x = eval t x p := by
  induction p with
  | nil => rfl
  | cons a rest ih =>
      obtain ⟨c, w⟩ := a
      simp [polynomialMap, wordMap, eval]
      exact ih _

/-- Numeric values of a length-three witness are zero-based basis indices. -/
def basisTuple {d : Nat} (i j k : Fin d) : Fin 3 → Fin d :=
  Fin.cons i (Fin.cons j (Fin.cons k Fin.elim0))

private theorem basisTupleComplete {d : Nat} (f : Fin 3 → Fin d) :
    basisTuple (f 0) (f 1) (f 2) = f := by
  funext v
  fin_cases v <;> rfl

@[simp] private theorem eqMulZero (a : Exact) : eqMul a (eqRat 0) = eqRat 0 := by
  exact Prod.ext (by simp [eqMul_eq_raw, eqMulRaw, eqRat]) (by simp [eqMul_eq_raw, eqMulRaw, eqRat])

@[simp] private theorem eqZeroMul (a : Exact) : eqMul (eqRat 0) a = eqRat 0 := by
  exact Prod.ext (by simp [eqMul_eq_raw, eqMulRaw, eqRat]) (by simp [eqMul_eq_raw, eqMulRaw, eqRat])

@[simp] private theorem eqMulOne (a : Exact) : eqMul a (eqRat 1) = a := by
  exact Prod.ext (by simp [eqMul_eq_raw, eqMulRaw, eqRat]) (by simp [eqMul_eq_raw, eqMulRaw, eqRat])

private theorem eqSumSingle {n : Nat} (f : Fin n → Exact) (j : Fin n)
    (h : ∀ k, k ≠ j → f k = eqRat 0) : eqSum f = f j := by
  rw [eqSum_eq_finset]
  apply Prod.ext
  · change (∑ i, (f i).1) = (f j).1
    apply Finset.sum_eq_single j
    · intro k _ hk
      rw [h k hk]
      rfl
    · simp
  · change (∑ i, (f i).2) = (f j).2
    apply Finset.sum_eq_single j
    · intro k _ hk
      rw [h k hk]
      rfl
    · simp

def leftBasisProduct (t : Target) (i : Fin t.dim) (v : ExactVec t) : ExactVec t :=
  fun k => eqSum fun j => eqMul (coefficient t i j k) (v j)

def rightBasisProduct (t : Target) (u : ExactVec t) (j : Fin t.dim) : ExactVec t :=
  fun k => eqSum fun i => eqMul (coefficient t i j k) (u i)

private theorem exactProductLeftBasis (t : Target) (i : Fin t.dim) (v : ExactVec t) :
    exactProduct t (exactBasis t i) v = leftBasisProduct t i v := by
  funext k
  change (eqSum fun a => eqSum fun b => eqMul (eqMul (coefficient t a b k) (exactBasis t i a)) (v b)) = _
  calc
    _ = eqSum (fun b => eqMul (eqMul (coefficient t i b k) (exactBasis t i i)) (v b)) := by
      refine eqSumSingle _ i ?_
      intro a ha
      simp only [exactBasis, if_neg ha, eqMulZero, eqZeroMul]
      simp [eqSum_eq_finset, eqRat]
    _ = _ := by simp [exactBasis, leftBasisProduct]

private theorem exactProductRightBasis (t : Target) (u : ExactVec t) (j : Fin t.dim) :
    exactProduct t u (exactBasis t j) = rightBasisProduct t u j := by
  funext k
  unfold exactProduct rightBasisProduct
  apply congrArg eqSum
  funext i
  calc
    _ = eqMul (eqMul (coefficient t i j k) (u i)) (exactBasis t j j) := by
      refine eqSumSingle _ j ?_
      intro b hb
      simp [exactBasis, hb]
    _ = _ := by simp [exactBasis]

private theorem exactProductBasisPair (t : Target) (i j : Fin t.dim) :
    exactProduct t (exactBasis t i) (exactBasis t j) = coefficient t i j := by
  rw [exactProductLeftBasis]
  funext k
  change (eqSum fun b => eqMul (coefficient t i b k) (exactBasis t j b)) = _
  calc
    _ = eqMul (coefficient t i j k) (exactBasis t j j) := by
      refine eqSumSingle _ j ?_
      intro b hb
      simp [exactBasis, hb]
    _ = _ := by simp [exactBasis]

private theorem rightBasisProductBasisPair (t : Target) (i j : Fin t.dim) :
    rightBasisProduct t (exactBasis t i) j = coefficient t i j := by
  rw [← exactProductRightBasis, exactProductBasisPair]

/-- Evaluation on basis elements retains the table contraction but eliminates its zero columns. -/
def Word.onBasis {n : Nat} (t : Target) (x : Fin n → Fin t.dim) : Word n → ExactVec t
  | .var i => exactBasis t (x i)
  | .mul a b =>
    match a, b with
    | .var i, .var j => coefficient t (x i) (x j)
    | .var i, _ => leftBasisProduct t (x i) (b.onBasis t x)
    | _, .var j => rightBasisProduct t (a.onBasis t x) (x j)
    | _, _ => exactProduct t (a.onBasis t x) (b.onBasis t x)

private theorem Word.onBasis_eq {n : Nat} (t : Target) (x : Fin n → Fin t.dim) (w : Word n) :
    w.onBasis t x = w.exact t (fun i => exactBasis t (x i)) := by
  induction w with
  | var _ => rfl
  | mul a b ha hb =>
    cases a <;> cases b <;>
      simp_all [Word.onBasis, Word.exact, exactProductLeftBasis, exactProductRightBasis, rightBasisProductBasisPair]

def exactResidual (t : Target) (p : Polynomial 3)
    (witness : Fin 3 → Fin t.dim) : ExactVec t :=
  match p with
  | [] => fun _ => eqRat 0
  | (c, w) :: rest =>
    fun k => eqAdd (eqMul (eqRat c) (w.onBasis t witness k)) (exactResidual t rest witness k)

private theorem exactResidual_eq (t : Target) (p : Polynomial 3)
    (witness : Fin 3 → Fin t.dim) :
    exactResidual t p witness = evalExact t (fun i => exactBasis t (witness i)) p := by
  induction p with
  | nil => rfl
  | cons term rest ih =>
      obtain ⟨c, w⟩ := term
      simp [exactResidual, evalExact, Word.onBasis_eq, ih]


/-- Every ordered basis triple and every output coordinate are regenerated. -/
def exhaustiveZero (t : Target) (p : Polynomial 3) : Bool :=
  (List.finRange t.dim).all fun i =>
    (List.finRange t.dim).all fun j =>
      (List.finRange t.dim).all fun k =>
        (List.finRange t.dim).all fun l =>
          decide (exactResidual t p (basisTuple i j k) l = eqRat 0)

def matchingResidual (t : Target) (p : Polynomial 3)
    (witness : Fin 3 → Fin t.dim) (reported : ExactVec t) : Bool :=
  (List.finRange t.dim).all fun l => decide (exactResidual t p witness l = reported l)

theorem verifyResidual (t : Target) (p : Polynomial 3)
    (witness : Fin 3 → Fin t.dim) (reported : ExactVec t)
    (h : matchingResidual t p witness reported = true) :
    exactResidual t p witness = reported := by
  funext l
  have hz := List.all_eq_true.mp h l (by simp)
  exact of_decide_eq_true hz

theorem certify (t : Target) (p : Polynomial 3)
    (valid : multilinearCheck p = true) (complete : exhaustiveZero t p = true) :
    Statement t p := by
  have multi := onePerVariable p valid
  let f := polynomialMap t p multi
  have hf : f = 0 := by
    apply Module.Basis.ext_multilinear (fun _ => Pi.basisFun ℝ (Fin t.dim))
    intro y
    change f (fun v => basis t (y v)) = 0
    rw [show f (fun v => basis t (y v)) = eval t (fun v => basis t (y v)) p
          from polynomialMapApply _ _ _ _]
    funext l
    have ha := List.all_eq_true.mp complete (y 0) (by simp)
    have hb := List.all_eq_true.mp ha (y 1) (by simp)
    have hc := List.all_eq_true.mp hb (y 2) (by simp)
    have hcoord : exactResidual t p (basisTuple (y 0) (y 1) (y 2)) l = eqRat 0 :=
      of_decide_eq_true (List.all_eq_true.mp hc l (by simp))
    rw [basisTupleComplete] at hcoord
    have he := congrArg embed hcoord
    simpa [exactResidual_eq] using he
  intro x
  rw [← polynomialMapApply t p multi x]
  change f x = 0
  rw [hf]
  rfl

theorem refute (t : Target) (p : Polynomial 3)
    (witness : Fin 3 → Fin t.dim) (coordinate : Fin t.dim)
    (nonzero : exactResidual t p witness coordinate ≠ eqRat 0) :
    ¬ Statement t p := by
  intro statement
  apply embedNeZero (exactResidual t p witness coordinate) nonzero
  have h := congrFun (statement (fun v => basis t (witness v))) coordinate
  simpa [exactResidual_eq] using h

end PentarnionProof

open Lean Elab Command Term

/--
Compare the actual kernel theorem type with an independently generated
expected proposition and reject every nonstandard transitive axiom. This
command is run inside the trusted Studio-generated replay file only.
-/
elab "#studio_audit" decl:ident ":" expected:term : command => do
  liftTermElabM do
    let stmt ← Term.elabTermEnsuringType expected (some (.sort .zero))
    Term.synthesizeSyntheticMVarsNoPostponing
    let stmt ← instantiateMVars stmt
    let name ← realizeGlobalConstNoOverloadWithInfo decl
    let info ← getConstInfo name
    unless info matches .thmInfo _ do
      throwError "Studio claim must be a declared theorem"
    unless ← Meta.isDefEq info.type stmt do
      throwError "Studio claim type differs from the expected proposition"
    let axs ← collectAxioms name
    for ax in axs do
      unless [`propext, `Classical.choice, `Quot.sound].contains ax do
        throwError "Studio claim depends on unapproved axiom {ax}"
    logInfo m!"PENTA_LEAN_AUDIT_OK_V1 axioms={axs.toList}"

