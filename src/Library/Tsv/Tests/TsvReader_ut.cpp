#include <concepts>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Tsv/TsvReader.h"

#include "Utility/Memory/Blob.h"

// A `TsvLine` is a range of its cells, and a view, even though it isn't default-constructible - a default-constructed
// line would point at no reader and have no meaning. C++20 originally required views to be default-initializable,
// P2325R3 dropped that.
static_assert(std::ranges::range<TsvLine>);
static_assert(std::ranges::view<TsvLine>);
static_assert(std::ranges::forward_range<TsvLine>);
static_assert(!std::default_initializable<TsvLine>);

static std::string_view pickedOverload(std::string_view) {
    return "string_view";
}

static std::string_view pickedOverload(std::string &&) {
    return "string";
}

UNIT_TEST(TsvCell, PicksTheStringViewOverload) {
    // A cell should pick the view in an `f(std::string_view)` + `f(std::string &&)` overload set, the shape `Split.h`
    // has with its string overload deleted.
    for (TsvLine cells : TsvReader("hello\tworld\r\n")) {
        EXPECT_EQ(pickedOverload(cells[0]), "string_view");

        // And both of these still work.
        std::string string = cells[0];
        std::string_view view = cells[1];
        EXPECT_EQ(string, "hello");
        EXPECT_EQ(view, "world");
    }
}

UNIT_TEST(TsvReader, Basics) {
    TsvReader reader("a\tb\tc\r\nd\te\tf\r\n");

    std::vector<std::string> values;
    for (TsvLine cells : reader) {
        EXPECT_EQ(cells.size(), 3);
        for (size_t i = 0; i < cells.size(); i++)
            values.push_back(cells[i]);
    }

    EXPECT_EQ(values, (std::vector<std::string>{"a", "b", "c", "d", "e", "f"}));
}

UNIT_TEST(TsvReader, HeaderLines) {
    std::vector<std::string> lines;
    for (TsvLine cells : TsvReader("h1\r\nh2\r\ndata\r\n").drop(2))
        lines.push_back(std::string(cells.str()));

    EXPECT_EQ(lines, (std::vector<std::string>{"data"}));
}

UNIT_TEST(TsvReader, DropCountsEmptyRows) {
    // Dropping a header should count its blank rows, and the headers of the game's tables have some.
    std::vector<std::string> lines;
    for (TsvLine cells : TsvReader("\t\t\r\nhead\r\n\t\t\r\ndata\r\n").drop(3).skip(&TsvLine::isBlank))
        lines.push_back(std::string(cells.str()));

    EXPECT_EQ(lines, (std::vector<std::string>{"data"}));
}

UNIT_TEST(TsvReader, EmptyRowsAreReadUnlessSkipped) {
    std::string_view data = "a\r\n\r\n\t\t\t\r\n   \t \r\nb\r\n";

    std::vector<std::string> all;
    for (TsvLine cells : TsvReader(data))
        all.push_back(cells[0]);
    EXPECT_EQ(all, (std::vector<std::string>{"a", "", "", "", "b"}));

    // Excel pads a table with runs of tabs past the last data row.
    std::vector<std::string> nonEmpty;
    for (TsvLine cells : TsvReader(data).skip(&TsvLine::isBlank))
        nonEmpty.push_back(cells[0]);
    EXPECT_EQ(nonEmpty, (std::vector<std::string>{"a", "b"}));

    std::vector<std::string> nonEmptyKept;
    for (TsvLine cells : TsvReader(data, {}, TSV_SPACES_KEPT).skip(&TsvLine::isBlank))
        nonEmptyKept.push_back(cells[0]);
    EXPECT_EQ(nonEmptyKept, (std::vector<std::string>{"a", "b"})); // A line of spaces is blank even when they're kept.
}

UNIT_TEST(TsvReader, LineWithEmptyFirstCellIsNotBlank) {
    // A line with data only between an empty first and an empty last cell should not count as blank.
    TsvReader reader("\tA\t\r\n");

    size_t count = 0;
    for (TsvLine cells : reader.skip(&TsvLine::isBlank)) {
        count++;
        EXPECT_TRUE(cells[0].empty());
        EXPECT_EQ(cells[1], "A");
        EXPECT_TRUE(cells[2].empty());
    }
    EXPECT_EQ(count, 1);
}

UNIT_TEST(TsvReader, ReadingPastTheLastCell) {
    TsvReader reader("a\tb\r\n");

    for (TsvLine cells : reader) {
        EXPECT_EQ(cells.size(), 2);
        EXPECT_TRUE(cells[2].empty());
        EXPECT_TRUE(cells[100].empty());
    }
}

UNIT_TEST(TsvReader, Trimming) {
    // Cells routinely carry leading spaces, e.g. " 1-5".
    TsvReader reader(" a \t  \t 42 \r\n");

    for (TsvLine cells : reader) {
        EXPECT_EQ(cells[0], "a");
        EXPECT_TRUE(cells[1].empty());
        EXPECT_EQ(cells[2].as<int>(), 42);
    }
}

UNIT_TEST(TsvReader, QuotedSpacesAreBlank) {
    // A line whose cells hold nothing but spaces, quoted or not, should be blank in both modes.
    for (TsvSpaces spaces : {TSV_SPACES_TRIMMED, TSV_SPACES_KEPT}) {
        std::vector<std::string> lines;
        for (TsvLine cells : TsvReader("\" \"\t  \r\nb\r\n", {}, spaces).skip(&TsvLine::isBlank))
            lines.push_back(cells[0]);
        EXPECT_EQ(lines, (std::vector<std::string>{"b"}));
    }
}

UNIT_TEST(TsvReader, KeptSpacesStayAroundCells) {
    // A `TSV_SPACES_KEPT` reader should trim no cell, and should unquote only the cells that start with a quote.
    TsvReader reader(" a \t\" b \"\t 42\t \"c\"\r\n", {}, TSV_SPACES_KEPT);

    size_t count = 0;
    for (TsvLine cells : reader) {
        count++;
        EXPECT_EQ(cells[0], " a ");
        EXPECT_EQ(cells[1], " b ");
        EXPECT_EQ(cells[2], " 42");
        EXPECT_EQ(cells[3], " \"c\"");
    }
    EXPECT_EQ(count, 1);
}

UNIT_TEST(TsvReader, QuotedCellsKeepTheirSpaces) {
    // A quoted cell should keep the spaces inside its quotes, and lose the ones outside them.
    TsvReader reader("\" a \"\t \" b\" \r\n");

    for (TsvLine cells : reader) {
        EXPECT_EQ(cells[0], " a ");
        EXPECT_EQ(cells[1], " b");
    }
}

UNIT_TEST(TsvReader, Unquoting) {
    TsvReader reader("\"quoted\"\tplain\t\"\"\r\n");

    for (TsvLine cells : reader) {
        EXPECT_EQ(cells[0], "quoted");
        EXPECT_EQ(cells[1], "plain");
        EXPECT_TRUE(cells[2].empty());
    }
}

UNIT_TEST(TsvReader, UnquotingDoubledQuotes) {
    // This is what Excel writes out for a cell containing a double quote.
    TsvReader reader("\"small laboratory.  Good place for \"\"experimental\"\" items.\"\r\n");

    for (TsvLine cells : reader)
        EXPECT_EQ(cells[0], "small laboratory.  Good place for \"experimental\" items.");
}

UNIT_TEST(TsvReader, UnquotedCellsKeepDoubledQuotes) {
    // The `""` escaping only applies inside a quoted cell.
    TsvReader reader("a\"\"b\r\n");

    for (TsvLine cells : reader)
        EXPECT_EQ(cells[0], "a\"\"b");
}

UNIT_TEST(TsvReader, UnquotingUnterminatedQuote) {
    TsvReader reader("\"no closing quote\r\n");

    for (TsvLine cells : reader)
        EXPECT_EQ(cells[0], "no closing quote");
}

UNIT_TEST(TsvReader, TwoUnquotedCellsCoexist) {
    // Two cells of one line that needed un-doubling should both stay valid.
    TsvReader reader("\"a\"\"b\"\t\"c\"\"d\"\r\n");

    for (TsvLine cells : reader) {
        std::string_view first = cells[0];
        std::string_view second = cells[1];
        EXPECT_EQ(first, "a\"b");
        EXPECT_EQ(second, "c\"d");
    }
}

UNIT_TEST(TsvReader, ScratchIsReusedBetweenLines) {
    TsvReader reader("\"a\"\"a\"\r\n\"b\"\"b\"\r\n");

    std::vector<std::string> values;
    for (TsvLine cells : reader)
        values.push_back(cells[0]);

    EXPECT_EQ(values, (std::vector<std::string>{"a\"a", "b\"b"}));
}

UNIT_TEST(TsvReader, LineNumbersAreOneBasedAndCountEverything) {
    std::vector<size_t> numbers;
    for (TsvLine cells : TsvReader("h\r\n\r\na\r\nb\r\n").drop(1).skip(&TsvLine::isBlank))
        numbers.push_back(cells.lineNumber());

    EXPECT_EQ(numbers, (std::vector<size_t>{3, 4}));
}

UNIT_TEST(TsvReader, ParseErrorMentionsPosition) {
    TsvReader reader("1\tnope\r\n", "table.txt");

    for (TsvLine cells : reader) {
        EXPECT_EQ(cells[0].as<int>(), 1);
        EXPECT_THROW_MESSAGE((void) cells[1].as<int>(), "table.txt:1:2"); // 1-based line and column.
    }
}

UNIT_TEST(TsvCell, SubstrKeepsThePosition) {
    // A substring of a cell should still report the cell's file and column when it doesn't parse.
    TsvReader reader("skip\tE12\tEnope\r\n", "table.txt");

    for (TsvLine cells : reader) {
        EXPECT_EQ(cells[1].substr(1).as<int>(), 12);
        EXPECT_THROW_MESSAGE((void) cells[2].substr(1).as<int>(), "table.txt:1:3"); // 1-based line and column.
    }
}

UNIT_TEST(TsvCell, ThrowParseErrorPrefixesTheMessage) {
    // A rejected cell should report its position and then the message, and so should a cell past the end of the line.
    // A table without a name should be reported as `<tsv>`.
    TsvReader named("header\r\na\tb\r\n", "table.txt");
    TsvLine cells = *named.drop(1).begin();
    EXPECT_THROW_MESSAGE(cells[1].throwParseError("bad"), "table.txt:2:2: bad");
    EXPECT_THROW_MESSAGE(cells[2].throwParseError("bad"), "table.txt:2:3: bad");

    TsvReader unnamed("a\r\n");
    EXPECT_THROW_MESSAGE((*unnamed.begin())[0].throwParseError("bad"), "<tsv>:1:1: bad");
}

UNIT_TEST(TsvLine, IsARangeOfCells) {
    // A line should iterate as its cells.
    TsvReader reader("skip\t10\t20\t30\r\n");

    for (TsvLine cells : reader) {
        std::vector<std::string> tail;
        for (std::string_view cell : cells.drop(1))
            tail.push_back(std::string(cell));
        EXPECT_EQ(tail, (std::vector<std::string>{"10", "20", "30"}));
    }
}

UNIT_TEST(TsvLine, CellsReportPosition) {
    // Cells reached by iterating a line should report their file and column when they don't parse.
    TsvReader reader("skip\t10\tnope\r\n", "table.txt");

    for (TsvLine cells : reader)
        for (TsvCell cell : cells.drop(2))
            EXPECT_THROW_MESSAGE((void) cell.as<int>(), "table.txt:1:3"); // 1-based line and column.
}

UNIT_TEST(TsvReader, EmptyInput) {
    TsvReader reader("");

    size_t count = 0;
    for ([[maybe_unused]] TsvLine cells : reader)
        count++;

    EXPECT_EQ(count, 0);
}

UNIT_TEST(TsvReader, HeaderLongerThanInput) {
    size_t count = 0;
    for ([[maybe_unused]] TsvLine cells : TsvReader("a\r\n").drop(5))
        count++;

    EXPECT_EQ(count, 0);
}

UNIT_TEST(TsvReader, NoTrailingNewline) {
    TsvReader reader("a\tb");

    for (TsvLine cells : reader) {
        EXPECT_EQ(cells.size(), 2);
        EXPECT_EQ(cells[1], "b");
    }
}

UNIT_TEST(TsvReader, BareNewlinesStayInsideCells) {
    // Paragraph breaks inside quoted values are bare LFs, so only CRLF separates records.
    TsvReader reader("1\t\"first\n\nsecond\"\r\n2\tplain\r\n");

    std::vector<std::string> values;
    for (TsvLine cells : reader)
        values.push_back(cells[1]);

    EXPECT_EQ(values, (std::vector<std::string>{"first\n\nsecond", "plain"}));
}

UNIT_TEST(TsvReader, ScratchGrowthKeepsEarlierCellsValid) {
    // Growing the scratch buffer should not move the strings that the earlier cells of the line point into.
    std::string data;
    for (int i = 0; i < 100; i++)
        data += "\"a\"\"" + std::to_string(i) + "\"\t";
    data += "last\r\n";

    TsvReader reader(data);
    for (TsvLine cells : reader) {
        EXPECT_EQ(cells.size(), 101);
        EXPECT_EQ(cells[0], "a\"0");
        EXPECT_EQ(cells[63], "a\"63");
        EXPECT_EQ(cells[99], "a\"99");
        EXPECT_EQ(cells[100], "last");
    }
}

UNIT_TEST(TsvReader, BlobConstructor) {
    Blob blob = Blob::view("a\tb\r\n").withDisplayPath("test.txt");

    for (TsvLine cells : TsvReader(blob)) {
        EXPECT_EQ(cells[1], "b");
        EXPECT_THROW_MESSAGE((void) cells[1].as<int>(), "test.txt:1:2");
    }
}
