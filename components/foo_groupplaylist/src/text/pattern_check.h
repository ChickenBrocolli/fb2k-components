#pragma once

#include <string_view>

// What is wrong with a pattern a user typed, for the one red line under it in the preset editor. Only the mistakes
// a look at the pattern finds: a % without its partner, and [ ] that do not pair. Text in quotes is skipped, as
// foobar2000 reads it, and so are brackets inside a %field%.
enum class PatternProblem { None, UnpairedPercent, MissingCloseBracket, MissingOpenBracket };

inline PatternProblem ProblemOfPattern(std::string_view pattern) {
	bool quoted = false;
	bool inField = false;
	int depth = 0;
	for (const char c : pattern) {
		if (c == '\'' && !inField) {
			quoted = !quoted;
			continue;
		}
		if (quoted) continue;
		if (c == '%') {
			inField = !inField;
			continue;
		}
		if (inField) continue;
		if (c == '[') {
			++depth;
		} else if (c == ']') {
			if (depth == 0) return PatternProblem::MissingOpenBracket;
			--depth;
		}
	}
	if (inField) return PatternProblem::UnpairedPercent;
	if (depth > 0) return PatternProblem::MissingCloseBracket;
	return PatternProblem::None;
}
