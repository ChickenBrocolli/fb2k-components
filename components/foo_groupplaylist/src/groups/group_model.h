#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

// Splits a list into albums, and each album into blocks.
//
// An album starts at every item whose album key differs from the key of the item before it,
// so a key that comes back later starts another album. Inside an album, a block starts at
// every item whose block key differs from the one before it. An album start is always a block start.
//
// On screen an album gets a header line, and a block gets its own cover image and info lines.
//
// Subgroups add label rows such as "Disc 2" above a track. Each subgroup level has one text
// per item. A block start shows the text of every level. Inside a block, the first level whose
// text changed and every level below it show their text. An empty text shows no row.
//
// Standard library only, so the unit tests build without the foobar2000 SDK.
class GroupModel {
public:
	// key: the header lines joined (group_keys.h). ends: per header line, the text at its right end; empty until set.
	struct Album {
		size_t firstItem;
		size_t firstBlock;
		std::string key;
		std::vector<std::string> ends;

		std::string EndOfLine(size_t line) const { return line < ends.size() ? ends[line] : std::string(); }
	};

	struct Block {
		size_t firstItem;
		size_t album;
	};

	// Label rows drawn above one item. Levels firstLevel and deeper show their text, lineCount of them non-empty.
	struct Label {
		size_t item;
		size_t firstLevel;
		size_t lineCount;
	};

	// One label row on screen: its level, its text, and the text at its right end, empty until set.
	struct LabelLine {
		size_t level;
		std::string text;
		std::string end;
	};

	typedef std::vector<std::string> Keys;

	// Every list holds one entry per item. subgroupTexts holds one list per subgroup level, outermost first.
	// With hideUniformLabels, a label level whose text is the same for every track of an album shows no
	// label in that album, such as "Disc 1" on an album that has one disc.
	void Rebuild(const Keys& albumKeys, const Keys& blockKeys, const std::vector<Keys>& subgroupTexts = {}, bool hideUniformLabels = false) {
		m_albums.clear();
		m_blocks.clear();
		m_labels.clear();
		m_labelLines.clear();
		m_labelLinesBefore.assign(1, 0);
		m_levelShown.clear();
		m_itemCount = albumKeys.size();
		const size_t levels = subgroupTexts.size();

		// Which levels each album shows, worked out before the labels so that hidden levels count as empty.
		std::vector<size_t> albumOfItem(m_itemCount);
		for (size_t item = 0; item < m_itemCount; ++item) {
			const bool newAlbum = item == 0 || albumKeys[item] != albumKeys[item - 1];
			if (newAlbum) m_levelShown.push_back(std::vector<bool>(levels, !hideUniformLabels));
			albumOfItem[item] = m_levelShown.size() - 1;
			if (!newAlbum) {
				for (size_t level = 0; level < levels; ++level) {
					if (subgroupTexts[level][item] != subgroupTexts[level][item - 1]) m_levelShown.back()[level] = true;
				}
			}
		}
		const auto text = [&](size_t level, size_t item) -> const std::string& {
			static const std::string empty;
			return m_levelShown[albumOfItem[item]][level] ? subgroupTexts[level][item] : empty;
		};

		for (size_t item = 0; item < m_itemCount; ++item) {
			const bool newAlbum = item == 0 || albumKeys[item] != albumKeys[item - 1];
			const bool newBlock = newAlbum || blockKeys[item] != blockKeys[item - 1];
			if (newAlbum) m_albums.push_back({ item, m_blocks.size(), albumKeys[item], {} });
			if (newBlock) m_blocks.push_back({ item, m_albums.size() - 1 });

			size_t firstLevel = 0;
			if (!newBlock) {
				while (firstLevel < levels && text(firstLevel, item) == text(firstLevel, item - 1)) ++firstLevel;
			}
			size_t lineCount = 0;
			for (size_t level = firstLevel; level < levels; ++level) {
				if (text(level, item).empty()) continue;
				m_labelLines.push_back({ level, text(level, item), {} });
				++lineCount;
			}
			if (lineCount > 0) {
				m_labels.push_back({ item, firstLevel, lineCount });
				m_labelLinesBefore.push_back(m_labelLinesBefore.back() + lineCount);
			}
		}
	}

	size_t ItemCount() const { return m_itemCount; }

	// False when a label level is hidden in the album that holds item. item must be below ItemCount().
	bool IsLevelShown(size_t item, size_t level) const {
		const std::vector<bool>& shown = m_levelShown[AlbumIndexOf(item)];
		return level < shown.size() && shown[level];
	}

	size_t AlbumCount() const { return m_albums.size(); }
	const Album& AlbumAt(size_t album) const { return m_albums[album]; }
	size_t AlbumIndexOf(size_t item) const { return IndexOf(m_albums, item); }
	size_t AlbumBlockEnd(size_t album) const {
		return album + 1 < m_albums.size() ? m_albums[album + 1].firstBlock : m_blocks.size();
	}

	size_t BlockCount() const { return m_blocks.size(); }
	const Block& BlockAt(size_t block) const { return m_blocks[block]; }
	size_t BlockIndexOf(size_t item) const { return IndexOf(m_blocks, item); }
	size_t BlockSize(size_t block) const {
		const size_t end = block + 1 < m_blocks.size() ? m_blocks[block + 1].firstItem : m_itemCount;
		return end - m_blocks[block].firstItem;
	}
	// The items of an album or a block: from the first up to, not including, the second.
	std::pair<size_t, size_t> AlbumItems(size_t album) const {
		return { m_albums[album].firstItem, album + 1 < m_albums.size() ? m_albums[album + 1].firstItem : m_itemCount };
	}
	std::pair<size_t, size_t> BlockItems(size_t block) const {
		return { m_blocks[block].firstItem, m_blocks[block].firstItem + BlockSize(block) };
	}
	bool IsLastBlockOfAlbum(size_t block) const {
		return block + 1 == AlbumBlockEnd(m_blocks[block].album);
	}

	// Returns null when no label row sits above the item.
	const Label* LabelAt(size_t item) const {
		const size_t index = FirstLabelAtOrAfter(item);
		return index < m_labels.size() && m_labels[index].item == item ? &m_labels[index] : nullptr;
	}
	// The label rows above the item, top to bottom: the levels that show text there. Empty without a label.
	std::span<const LabelLine> LabelLinesOf(size_t item) const {
		const size_t index = FirstLabelAtOrAfter(item);
		if (index >= m_labels.size() || m_labels[index].item != item) return {};
		return std::span<const LabelLine>(m_labelLines).subspan(m_labelLinesBefore[index], m_labels[index].lineCount);
	}
	// The level of the label row at line (0 is the top one) above the item. None past its label rows.
	std::optional<size_t> LevelAtLine(size_t item, size_t line) const {
		const std::span<const LabelLine> lines = LabelLinesOf(item);
		if (line >= lines.size()) return std::nullopt;
		return lines[line].level;
	}
	size_t LabelLineCount() const { return m_labelLines.size(); }
	size_t LabelLinesInBlock(size_t block) const {
		const size_t first = m_blocks[block].firstItem;
		return m_labelLinesBefore[FirstLabelAtOrAfter(first + BlockSize(block))] - m_labelLinesBefore[FirstLabelAtOrAfter(first)];
	}

	// The section at a label level that holds item: from the first item up to, not including, the second. A section
	// starts at a label row that shows that level or an outer one, runs to the next such row, and never leaves its cover
	// block. A block without such rows is one section. item must be below ItemCount().
	std::pair<size_t, size_t> SectionItems(size_t item, size_t level) const {
		const auto [blockFirst, blockEnd] = BlockItems(BlockIndexOf(item));
		const auto opensSection = [&](size_t at) {
			const Label* label = LabelAt(at);
			return label && label->firstLevel <= level;
		};
		size_t first = item;
		while (first > blockFirst && !opensSection(first)) --first;
		size_t end = item + 1;
		while (end < blockEnd && !opensSection(end)) ++end;
		return { first, end };
	}

	// What shows, set once the groups are made (group_values.h): a header's lines joined as its key, where a line shows
	// other text than it was grouped by, and the text at the right end of each.
	void SetAlbumShown(size_t album, std::string key, std::vector<std::string> ends) {
		m_albums[album].key = std::move(key);
		m_albums[album].ends = std::move(ends);
	}
	// The same for the label row at line (0 is the top one) above item.
	void SetLabelShown(size_t item, size_t line, std::string text, std::string end) {
		LabelLine& shown = m_labelLines[m_labelLinesBefore[FirstLabelAtOrAfter(item)] + line];
		shown.text = std::move(text);
		shown.end = std::move(end);
	}

	// The same albums, blocks and label rows over the same items, so every row keeps its place and height. Only what
	// the headers and label rows show can differ.
	bool SameLayout(const GroupModel& other) const {
		const auto sameAlbum = [](const Album& a, const Album& b) { return a.firstItem == b.firstItem && a.firstBlock == b.firstBlock; };
		const auto sameBlock = [](const Block& a, const Block& b) { return a.firstItem == b.firstItem && a.album == b.album; };
		const auto sameLabel = [](const Label& a, const Label& b) { return a.item == b.item && a.firstLevel == b.firstLevel && a.lineCount == b.lineCount; };
		const auto sameLine = [](const LabelLine& a, const LabelLine& b) { return a.level == b.level; };
		return m_itemCount == other.m_itemCount && m_levelShown == other.m_levelShown
			&& std::equal(m_albums.begin(), m_albums.end(), other.m_albums.begin(), other.m_albums.end(), sameAlbum)
			&& std::equal(m_blocks.begin(), m_blocks.end(), other.m_blocks.begin(), other.m_blocks.end(), sameBlock)
			&& std::equal(m_labels.begin(), m_labels.end(), other.m_labels.begin(), other.m_labels.end(), sameLabel)
			&& std::equal(m_labelLines.begin(), m_labelLines.end(), other.m_labelLines.begin(), other.m_labelLines.end(), sameLine);
	}

	// What shows other text than in other, which has the same layout (SameLayout): the albums whose header changed, and
	// the items whose label rows changed.
	struct TextChanges {
		std::vector<size_t> albums;
		std::vector<size_t> labelItems;
	};
	TextChanges TextsChangedFrom(const GroupModel& other) const {
		TextChanges changes;
		for (size_t album = 0; album < m_albums.size(); ++album) {
			if (m_albums[album].key != other.m_albums[album].key || m_albums[album].ends != other.m_albums[album].ends) changes.albums.push_back(album);
		}
		for (size_t label = 0; label < m_labels.size(); ++label) {
			for (size_t line = m_labelLinesBefore[label]; line < m_labelLinesBefore[label + 1]; ++line) {
				if (m_labelLines[line].text == other.m_labelLines[line].text && m_labelLines[line].end == other.m_labelLines[line].end) continue;
				changes.labelItems.push_back(m_labels[label].item);
				break;
			}
		}
		return changes;
	}

private:
	// item must be below ItemCount().
	template<typename Range> static size_t IndexOf(const std::vector<Range>& ranges, size_t item) {
		const auto next = std::upper_bound(ranges.begin(), ranges.end(), item,
			[](size_t value, const Range& range) { return value < range.firstItem; });
		return static_cast<size_t>(next - ranges.begin()) - 1;
	}

	size_t FirstLabelAtOrAfter(size_t item) const {
		const auto found = std::lower_bound(m_labels.begin(), m_labels.end(), item,
			[](const Label& label, size_t value) { return label.item < value; });
		return static_cast<size_t>(found - m_labels.begin());
	}

	std::vector<Album> m_albums;
	// Per album, per label level: false when the level is hidden in that album.
	std::vector<std::vector<bool>> m_levelShown;
	std::vector<Block> m_blocks;
	std::vector<Label> m_labels;
	// The rows of every label, label after label.
	std::vector<LabelLine> m_labelLines;
	// m_labelLinesBefore[n] is the total line count of the first n labels. One entry more than m_labels.
	std::vector<size_t> m_labelLinesBefore = { 0 };
	size_t m_itemCount = 0;
};
