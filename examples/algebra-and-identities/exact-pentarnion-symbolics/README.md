# Exact ordered Pentarnion coefficients

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script |
| --- |
| [`basis-and-grouping.p`](basis-and-grouping.p) |
| [`coordinate-derivatives.p`](coordinate-derivatives.p) |

## Project notes

`basis-and-grouping.p` demonstrates the exact normalized multiplication table, both bracketings, a nonzero associator, exact rational/radical cancellation and a symbolic gamma=1/2 context. `coordinate-derivatives.p` declares scalar and Pentarnion variables, inspects real-coordinate derivatives, substitutes an exact rational and emits inspectable native-function source.

symexpand(text\[,options(reals="a,b",pentarnions="p,q",gamma="1/2")\]) returns an immutable record with c0..c4 exact scalar coefficient strings, source\_expression (the original grouped input), expression (expanded form), gamma and explicit domain declarations. symcoeff(record,0..4) returns a string. sympentdiff(record,"p0") differentiates one central real coordinate; sympentsubs(record,"a","1/2") substitutes an exact real expression. sympentnumeric(record\[,options(real\_coordinate=value,...)\]) returns a Pentarnion only if the record gamma matches the current workspace context. sympenttext(record) shows the explicit coefficient expression. sympentcode(record\[,"function\_name"\]) returns a checked native function.

Declared Pentarnion p introduces independent central real p0..p4 coordinates. Unknown symbols and conflicting declarations fail; no variable is implicitly assumed real or associative. Product Groups are evaluated in their input order before coefficient expansion; only the central real coefficient polynomials are commuted/combined. This never applies associativity to Pentarnion products. The original formal sym/symdiff/symsubs/symsimplify interfaces are unchanged.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
