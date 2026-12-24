#pragma once

#include <cstddef>
#include <string>
#include <vector>

// Standard library only, so the unit tests build without the foobar2000 SDK.

// Items joined by ", ", the first shown of them and then how many more: "A, B, C +17".
inline std::string ShortList(const std::vector<std::string>& items, size_t shown) {
	std::string text;
	for (size_t index = 0; index < items.size() && index < shown; ++index) text += (index > 0 ? ", " : "") + items[index];
	if (items.size() > shown) text += " +" + std::to_string(items.size() - shown);
	return text;
}
