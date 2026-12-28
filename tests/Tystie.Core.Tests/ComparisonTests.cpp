#include <random>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Comparison/SequenceComparer.h"
#include "Comparison/TextComparer.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace tystie::tests
{

namespace
{

// "=" same, "~" changed, "-" removed, "+" added, "!" replaced.
std::string KindsOf(std::string_view left, std::string_view right, const CompareOptions& options = {})
{
    const Comparison comparison = CompareTexts(left, right, options, {}).value();
    std::string kinds;
    for (const ComparedRow& row : comparison.rows)
    {
        kinds += "=~-+!"[static_cast<size_t>(row.kind)];
    }
    const auto count = [](const std::string& text) {
        return static_cast<size_t>(std::ranges::count(text, '\n'));
    };
    Assert::AreEqual(comparison.rows.size(), count(comparison.left.text));
    Assert::AreEqual(comparison.rows.size(), count(comparison.right.text));
    return kinds;
}

// What is left after taking out the unequal parts has to be the same on both sides.
void AssertValid(const std::vector<int>& left, const std::vector<int>& right)
{
    const std::vector<UnequalPart> parts = CompareSequences(left, right, {}).value();
    size_t leftIndex = 0;
    size_t rightIndex = 0;
    const auto compareUntil = [&](size_t leftEnd, size_t rightEnd) {
        Assert::AreEqual(leftEnd - leftIndex, rightEnd - rightIndex);
        for (; leftIndex < leftEnd; ++leftIndex, ++rightIndex)
        {
            Assert::AreEqual(left[leftIndex], right[rightIndex]);
        }
    };
    for (const UnequalPart& part : parts)
    {
        Assert::IsTrue(part.leftCount + part.rightCount > 0);
        compareUntil(part.leftStart, part.rightStart);
        leftIndex += part.leftCount;
        rightIndex += part.rightCount;
    }
    compareUntil(left.size(), right.size());
}

} // namespace

TEST_CLASS(ComparisonTests)
{
public:
    TEST_METHOD(FindsAddedRemovedAndChangedLines)
    {
        Assert::AreEqual("", KindsOf("", "").c_str());
        Assert::AreEqual("==", KindsOf("a\nb\n", "a\nb\n").c_str());
        Assert::AreEqual("=+=", KindsOf("a\nb\n", "a\nx\nb\n").c_str());
        Assert::AreEqual("-==", KindsOf("x\na\nb\n", "a\nb\n").c_str());
        Assert::AreEqual("+", KindsOf("", "a").c_str());
        Assert::AreEqual("=~=", KindsOf("a\nint x = 1;\nb", "a\nint x = 2;\nb").c_str());
        Assert::AreEqual("=!=", KindsOf("a\nabc def\nb", "a\n12345678\nb").c_str());
        Assert::AreEqual("~+", KindsOf("one two three", "one two four\nnew").c_str());
    }

    TEST_METHOD(MarksTheExactPlace)
    {
        const Comparison comparison = CompareTexts("a\nint x = 10;\n", "a\nint y = 10;\n", {}, {}).value();
        Assert::AreEqual(size_t{1}, comparison.left.differences.size());
        const TextRange range = comparison.right.differences.at(0);
        Assert::AreEqual("y", comparison.right.text.substr(range.start, range.length).c_str());
        Assert::AreEqual(size_t{1}, comparison.differences.at(0));
        // In the numbers of the original lines.
        Assert::AreEqual(size_t{1}, comparison.rows.at(1).left.value());
    }

    TEST_METHOD(CanIgnoreSpacesAndLineEndings)
    {
        Assert::AreEqual("~", KindsOf("a b\r\n", "a b\n").c_str());
        Assert::AreEqual("=", KindsOf("a b\r\n", "a b\n", {.ignoresLineEndings = true}).c_str());
        Assert::AreEqual("~", KindsOf("a b c", "a b c\n").c_str());
        Assert::AreEqual("~", KindsOf("\tint a;", "    int  a;").c_str());
        Assert::AreEqual("=", KindsOf("\tint a;", "    int  a;", {.ignoresSpaces = true}).c_str());
        const Comparison comparison =
            CompareTexts("int  a = 1;", "int a = 2;", {.ignoresSpaces = true}, {}).value();
        Assert::AreEqual(size_t{1}, comparison.left.differences.size());
    }

    TEST_METHOD(FindsAMovedPartByItsUniqueLines)
    {
        // The braces exist several times and must not be matched wrongly.
        Assert::AreEqual("==++++=", KindsOf("x\n}\nend\n", "x\n}\n\nnew\n{\n}\nend\n").c_str());
    }

    TEST_METHOD(IsRightForAnySequence)
    {
        std::mt19937 random{7};
        for (int round = 0; round < 400; ++round)
        {
            // Few different values: nothing is unique. Many: nearly everything is.
            const int values = round % 2 == 0 ? 3 : 60;
            const auto create = [&] {
                std::vector<int> result(random() % 40);
                for (int& value : result)
                {
                    value = static_cast<int>(random() % static_cast<unsigned>(values));
                }
                return result;
            };
            AssertValid(create(), create());
        }
        // Too long for the shortest way.
        std::vector<int> left(4000, 1);
        std::vector<int> right(4000, 2);
        right[2000] = 1;
        AssertValid(left, right);
    }

    TEST_METHOD(FindsTheShortestWay)
    {
        // The example of the paper: five changes.
        const std::vector<int> left{1, 2, 3, 1, 2, 2, 1};
        const std::vector<int> right{3, 2, 1, 2, 1, 3};
        size_t changes = 0;
        const std::vector<UnequalPart> parts = CompareSequences(left, right, {}).value();
        for (const UnequalPart& part : parts)
        {
            changes += part.leftCount + part.rightCount;
        }
        Assert::AreEqual(size_t{5}, changes);
    }

    TEST_METHOD(ComparesLongTextsAndCanBeStopped)
    {
        std::string left;
        std::string right;
        for (int line = 0; line < 100'000; ++line)
        {
            left += "line " + std::to_string(line) + "\n}\n";
            right += line % 1000 == 0 ? "other\n" : "line " + std::to_string(line) + "\n}\n";
        }
        Assert::AreEqual(size_t{100}, CompareTexts(left, right, {}, {}).value().differences.size());
        std::stop_source stop;
        stop.request_stop();
        Assert::IsFalse(CompareTexts(left, right, {}, stop.get_token()).has_value());
    }
};

} // namespace tystie::tests
