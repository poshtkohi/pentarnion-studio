% String indices count Unicode scalar values, starting at 1.
string symbols = "π😀";
assert(text.length(symbols) == 2);
assert(text.slice(symbols, 1, 1) == "π");
assert(text.codepoint(symbols, 2) == 128512);
assert(text.from_codepoint(960) == "π");
assert(text.from_bytes(text.to_bytes(symbols)) == symbols);
assert(text.upper("straße") == "STRASSE");

% Build one code-generation line from a sequence of text fragments.
string label = text.trim("  radius  ");
real radius = text.parse_real("2.5e0");
record pieces = sequence("list", "");
pieces = seq_push(pieces, "const double ");
pieces = seq_push(pieces, label);
pieces = seq_push(pieces, " = ");
pieces = seq_push(pieces, text.format_real(radius, "general", 6));
pieces = seq_push(pieces, ";");
string declaration = text.join(pieces, "");
assert(declaration == "const double radius = 2.5;");
assert(text.find(declaration, "radius") == 14);
display(declaration);
