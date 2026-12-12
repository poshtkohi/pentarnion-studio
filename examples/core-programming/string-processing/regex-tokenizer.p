% Tokenize a small scientific expression. A parser would handle precedence.
string source = "α = 2.5 * radius";
string pattern = "\\p{L}[\\p{L}\\p{N}_]*|[0-9]+(?:[.][0-9]+)?|[-+*/=()]";
record tokens = regex.find_all(source, pattern);
assert(seq_size(tokens) == 5);
record identifier = seq_get(tokens, 1);
record literal = seq_get(tokens, 3);
assert(identifier.text == "α" && identifier.start == 1 && identifier.end == 1);
assert(literal.text == "2.5" && literal.start == 5 && literal.end == 7);

% Captures let a replacement refer to parts of the match by name.
string assignment = regex.replace(source, "(?<name>\\p{L}+)[ ]*=[ ]*", "${name}: ");
assert(assignment == "α: 2.5 * radius");

for (token_index=1:seq_size(tokens)) {
    record token = seq_get(tokens, token_index);
    display(token.start, token.text);
}
