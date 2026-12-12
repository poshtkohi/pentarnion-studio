# String and regular expression processing

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`text-processing.p`](text-processing.p) | String indices count Unicode scalar values, starting at 1. |
| [`regex-tokenizer.p`](regex-tokenizer.p) | Tokenize a small scientific expression. |

## Project notes

`text-processing.p` uses Unicode string positions, parses a scientific number, and joins fragments into a C++ declaration.

`regex-tokenizer.p` recognizes identifiers, numbers and operators in a small scientific expression, then reads the resulting token positions and text.

See Strings and text processing and Regular expressions under Core Programming in Help for the signatures and indexing rules.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
