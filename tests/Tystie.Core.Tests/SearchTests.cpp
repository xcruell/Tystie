#include <CppUnitTest.h>

#include <algorithm>
#include <chrono>
#include <thread>

#include <Windows.h>

#include "Search/FolderSearch.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace tystie::tests
{

namespace
{

std::vector<size_t> Starts(std::string_view text, SearchQuery query, std::optional<TextRange> scope = {})
{
    std::vector<size_t> starts;
    const auto matches =
        SearchEngine{std::move(query)}.FindAll(text, scope.value_or(TextRange{0, text.size()}), {});
    for (const TextRange& match : std::get<std::vector<TextRange>>(matches))
    {
        starts.push_back(match.start);
    }
    return starts;
}

using Numbers = std::vector<size_t>;

SearchQuery Pattern(std::string text)
{
    return {.text = std::move(text), .isPattern = true};
}

std::vector<TextRange> Ranges(std::string_view text, std::string pattern)
{
    return std::get<std::vector<TextRange>>(
        SearchEngine{Pattern(std::move(pattern))}.FindAll(text, {0, text.size()}, {}));
}

std::string ReplaceAll(std::string_view text, std::string pattern, std::string_view replacement)
{
    const TextRange all{0, text.size()};
    const auto plan =
        SearchEngine{Pattern(pattern)}.PlanReplacing(text, all, Ranges(text, pattern), replacement, {});
    return ReplaceRanges(text, std::get<std::vector<Replacement>>(plan));
}

struct FolderOutcome
{
    std::vector<FileMatches> files;
    FolderSearchSummary summary;

    [[nodiscard]] std::vector<std::wstring> Names() const
    {
        std::vector<std::wstring> names;
        for (const FileMatches& file : files)
        {
            names.push_back(std::filesystem::path{file.path}.filename().wstring());
        }
        std::ranges::sort(names);
        return names;
    }
};

FolderOutcome Search(FolderSearchRequest request)
{
    FolderOutcome outcome;
    outcome.summary =
        SearchFolder(request, [&](FileMatches file) { outcome.files.push_back(std::move(file)); }, {});
    return outcome;
}

} // namespace

TEST_CLASS(SearchEngineTests)
{
public:
    TEST_METHOD(FindsAllWithoutOverlap)
    {
        Assert::IsTrue(Starts("aaaa", {"aa", true}) == Numbers{0, 2});
        Assert::IsTrue(Starts("aaaa", {"AA"}) == Numbers{0, 2});
        Assert::IsTrue(Starts("aaaa", {"AA", true}).empty());
        Assert::IsTrue(Starts("abc", {""}).empty());
        Assert::IsTrue(Starts("", {"a"}).empty());
        Assert::IsTrue(Starts("ab", {"abc"}).empty());
    }

    TEST_METHOD(IgnoresCaseInOtherScripts)
    {
        Assert::IsTrue(Starts("\xC3\x84pfel \xC3\xA4", {"\xC3\xA4"}) == Numbers{0, 7});
        Assert::IsTrue(Starts("\xD0\x96\xD0\xB6", {"\xD0\xB6"}) == Numbers{0, 2});
        // The lower case of this letter needs one byte more.
        const auto longer = SearchEngine{{"\xE2\xB1\xA5"}}.FindAll("\xC8\xBA\xE2\xB1\xA5", {0, 5}, {});
        Assert::IsTrue(std::get<std::vector<TextRange>>(longer) == std::vector<TextRange>{{0, 2}, {2, 3}});
        // An emoji, whose bytes must not be found one by one.
        Assert::IsTrue(Starts("x\xF0\x9F\x98\x80y\xF0\x9F\x98\x80", {"\xF0\x9F\x98\x80"}) == Numbers{1, 6});
    }

    TEST_METHOD(FindsOnlyWholeWords)
    {
        const std::string text = "cat concat cat_ (cat) \xC3\xA4"
                                 "cat cat";
        Assert::IsTrue(Starts(text, {"cat", false, true}) == Numbers{0, 17, 28});
        Assert::IsTrue(Starts(text, {"cat", true, true}) == Numbers{0, 17, 28});
        // Nothing that is no word itself can be inside of one.
        Assert::IsTrue(Starts("a(b", {"(", true, true}) == Numbers{1});
        // The rejected one must not hide the next one that overlaps with it.
        Assert::IsTrue(Starts("a-a-a", {"a-a", true, true}) == Numbers{0});
        Assert::IsTrue(Starts("xa-a-a", {"a-a", true, true}) == Numbers{3});
    }

    TEST_METHOD(StaysInScope)
    {
        Assert::IsTrue(Starts("one one one", {"one"}, TextRange{1, 6}) == Numbers{4});
        Assert::IsTrue(Starts("one one one", {"one", true}, TextRange{1, 5}).empty());
        // The word goes on outside.
        Assert::IsTrue(Starts("ones", {"one", true, true}, TextRange{0, 3}).empty());
    }

    TEST_METHOD(FindsWhatLiesBetweenPieces)
    {
        std::string text(3 * 1024 * 1024, '.');
        const Numbers places{1024 * 1024 - 2, 2 * 1024 * 1024 - 1, text.size() - 4};
        for (const size_t place : places)
        {
            text.replace(place, 4, "Word");
        }
        Assert::IsTrue(Starts(text, {"word"}) == places);
        Assert::IsTrue(Starts(text, {"Word", true}) == places);
    }

    TEST_METHOD(Stops)
    {
        std::stop_source stop;
        stop.request_stop();
        for (const bool isPattern : {false, true})
        {
            const auto outcome =
                SearchEngine{{.text = "a", .isPattern = isPattern}}.FindAll("aaa", {0, 3}, stop.get_token());
            Assert::IsTrue(std::holds_alternative<SearchStopped>(outcome));
        }
    }

    TEST_METHOD(ReplacesRanges)
    {
        Assert::AreEqual<std::string>("1b1", ReplaceRanges("aba", {{{0, 1}, "1"}, {{2, 1}, "1"}}));
        Assert::AreEqual<std::string>("", ReplaceRanges("aa", {{{0, 1}, ""}, {{1, 1}, ""}}));
        Assert::AreEqual<std::string>("aba", ReplaceRanges("aba", {}));
    }
};

TEST_CLASS(PatternTests)
{
public:
    TEST_METHOD(FindsPatterns)
    {
        Assert::IsTrue(Starts("a1 b22 c", Pattern("\\d+")) == Numbers{1, 4});
        // Lines end with every kind of line ending, and the dot stays in its line.
        Assert::IsTrue(Ranges("one\r\ntwo\nthree", "^.+$") == std::vector<TextRange>{{0, 3}, {5, 3}, {9, 5}});
        Assert::IsTrue(Ranges("ab\r\n", "$") == std::vector<TextRange>{{2, 0}, {4, 0}});
        Assert::IsTrue(Starts("", Pattern("x")).empty());
        Assert::IsTrue(Starts("abc", Pattern("")).empty());
    }

    TEST_METHOD(FindsEverySecondAlternative)
    {
        // The check for stopping is a part of the first one only.
        Assert::IsTrue(Starts("xay b", Pattern("a|b")) == Numbers{1, 4});
        Assert::IsTrue(Starts("aXbX", Pattern("(?i)x")) == Numbers{1, 3});
    }

    TEST_METHOD(KnowsOtherScripts)
    {
        // Two umlauts, once as a letter and once regardless of case.
        Assert::IsTrue(Ranges("\xC3\x84 \xC3\xA4", "\\w") == std::vector<TextRange>{{0, 2}, {3, 2}});
        Assert::IsTrue(Starts("\xC3\x84 \xC3\xA4", Pattern("\xC3\xA4")) == Numbers{0, 3});
        // An empty match must not end inside of a character.
        Assert::IsTrue(Ranges("\xC3\x84", "x*") == std::vector<TextRange>{{0, 0}, {2, 0}});
    }

    TEST_METHOD(RespectsOptions)
    {
        Assert::IsTrue(Starts("Ab ab", {.text = "a.", .matchesCase = true, .isPattern = true}) == Numbers{3});
        Assert::IsTrue(
            Starts("cat concat cat_ cat", {.text = "c.t", .matchesWholeWords = true, .isPattern = true}) ==
            Numbers{0, 16});
        Assert::IsTrue(Starts("aaaa", Pattern("a+"), TextRange{1, 2}) == Numbers{1});
        Assert::IsTrue(Starts("ab ab", Pattern("^ab"), TextRange{3, 2}).empty());
    }

    TEST_METHOD(ExplainsWhatIsWrong)
    {
        using Kind = SearchProblem::Kind;
        const auto problem = [](const char* pattern) { return *SearchEngine{Pattern(pattern)}.Problem(); };
        Assert::IsTrue(problem("(a").kind == Kind::UnclosedGroup);
        Assert::IsTrue(problem("[a").kind == Kind::UnclosedSet);
        Assert::IsTrue(problem("*a").kind == Kind::NothingToRepeat);
        Assert::IsTrue(problem("\\").kind == Kind::InvalidPattern);
        // It counts characters.
        Assert::IsTrue(problem("\xC3\x84\xC3\x84)b") == SearchProblem{Kind::UnexpectedParenthesis, 3});
        Assert::IsFalse(SearchEngine{Pattern("(a)")}.Problem().has_value());
        Assert::IsFalse(SearchEngine{{"(a"}}.Problem().has_value());
    }

    TEST_METHOD(GivesUpInTime)
    {
        const std::string text(100'000, 'a');
        const auto outcome = SearchEngine{Pattern("(a+)+[bc]")}.FindAll(text, {0, text.size()}, {});
        Assert::IsTrue(std::get<SearchProblem>(outcome).kind == SearchProblem::Kind::TooExpensive);
    }

    TEST_METHOD(StopsWhileItIsSearching)
    {
        // Every start takes long, but never too long.
        const std::string text(2'000'000, 'a');
        std::stop_source stop;
        const std::jthread stopping{[&stop] {
            std::this_thread::sleep_for(std::chrono::milliseconds{200});
            stop.request_stop();
        }};
        const auto start = std::chrono::steady_clock::now();
        const auto outcome =
            SearchEngine{Pattern("a{1,9000}[bc]")}.FindAll(text, {0, text.size()}, stop.get_token());
        Assert::IsTrue(std::holds_alternative<SearchStopped>(outcome));
        Assert::IsTrue(std::chrono::steady_clock::now() - start < std::chrono::seconds{3});
    }

    TEST_METHOD(ReplacesWithGroups)
    {
        Assert::AreEqual<std::string>("b=a d=c", ReplaceAll("a=b c=d", "(\\w)=(\\w)", "$2=$1"));
        Assert::AreEqual<std::string>("<a>", ReplaceAll("a", "(?<name>a)", "<${name}>"));
        Assert::AreEqual<std::string>("a\nb", ReplaceAll("a,b", ",", "\\n"));
        Assert::AreEqual<std::string>("5$", ReplaceAll("x", "x", "5$$"));
        Assert::AreEqual<std::string>("- a\r\n- b", ReplaceAll("a\r\nb", "^", "- "));
        // One that did not take part is empty, and a long result needs more space than expected.
        Assert::AreEqual<std::string>("[]", ReplaceAll("b", "(a)|b", "[$1]"));
        const std::string word(5000, 'w');
        Assert::AreEqual(word + word, ReplaceAll(word, "(\\w+)", "$1$1"));
    }

    TEST_METHOD(ReplacesOnlyWhatWasChosen)
    {
        const std::string text = "a1 a2 a3";
        const SearchEngine engine{Pattern("a(\\d)")};
        const auto plan = engine.PlanReplacing(text, {0, text.size()}, {{3, 2}}, "b$1", {});
        Assert::AreEqual<std::string>("a1 b2 a3",
                                      ReplaceRanges(text, std::get<std::vector<Replacement>>(plan)));
        // Without a pattern, nothing in the new text has a meaning.
        const auto plain = SearchEngine{{"a2"}}.PlanReplacing(text, {0, text.size()}, {{3, 2}}, "$1\\n", {});
        Assert::AreEqual<std::string>("a1 $1\\n a3",
                                      ReplaceRanges(text, std::get<std::vector<Replacement>>(plain)));
    }

    TEST_METHOD(ExplainsAWrongReplacement)
    {
        const SearchEngine engine{Pattern("a")};
        for (const char* replacement : {"x$", "${1", "$7", "\\"})
        {
            const auto outcome = engine.PlanReplacing("a", {0, 1}, {{0, 1}}, replacement, {});
            Assert::IsTrue(std::get<SearchProblem>(outcome).kind == SearchProblem::Kind::InvalidReplacement);
        }
        const auto outcome = engine.PlanReplacing("a", {0, 1}, {{0, 1}}, "ab\\qc", {});
        Assert::AreEqual<size_t>(4, std::get<SearchProblem>(outcome).character);
    }

    TEST_METHOD(EscapesText)
    {
        const std::string special = "a.b*(c)[d]{2}\\^$|?+";
        Assert::IsTrue(Ranges(special, EscapePattern(special)) ==
                       std::vector<TextRange>{{0, special.size()}});
    }
};

TEST_CLASS(FolderSearchTests)
{
public:
    TEST_METHOD(SearchesForPatterns)
    {
        const TestFolder folder;
        const std::filesystem::path path = folder.Path() / L"a.txt";
        Put(path, "x=1\r\ny=2\r\n");
        const FolderOutcome outcome =
            Search({.folder = folder.Path().wstring(), .query = Pattern("(\\w)=(\\d)")});
        const FileMatches& file = outcome.files.at(0);
        Assert::AreEqual<size_t>(2, file.matches.size());
        const ReplaceOutcome replaced =
            ReplaceInFile(file.path, std::get<slipway::FileStamp>(file.state), file.codePage,
                          SearchEngine{Pattern("(\\w)=(\\d)")}, {file.matches[1].range}, "$2=$1");
        Assert::IsTrue(std::holds_alternative<slipway::WrittenFile>(replaced));
        Assert::AreEqual<std::string>("x=1\r\n2=y\r\n", Get(path));
    }

    TEST_METHOD(ReportsAWrongPattern)
    {
        const TestFolder folder;
        Put(folder.Path() / L"a.txt", "(a");
        const FolderOutcome outcome = Search({.folder = folder.Path().wstring(), .query = Pattern("(a")});
        Assert::IsTrue(outcome.summary.problem->kind == SearchProblem::Kind::UnclosedGroup);
        Assert::AreEqual<size_t>(0, outcome.summary.searchedFiles);
    }

    TEST_METHOD(DescribesMatches)
    {
        const TestFolder folder;
        Put(folder.Path() / L"a.txt", "first\r\n\tsecond needle here\nneedle needle");
        const FolderOutcome outcome = Search({.folder = folder.Path().wstring(), .query = {"needle"}});
        Assert::AreEqual<size_t>(1, outcome.files.size());
        Assert::AreEqual<size_t>(3, outcome.summary.matches);
        const std::vector<FoundMatch>& matches = outcome.files[0].matches;
        Assert::AreEqual<size_t>(2, matches[0].line);
        Assert::AreEqual<std::wstring>(L"second ", matches[0].before);
        Assert::AreEqual<std::wstring>(L"needle", matches[0].match);
        Assert::AreEqual<std::wstring>(L" here", matches[0].after);
        Assert::AreEqual<size_t>(3, matches[2].line);
        Assert::AreEqual<std::wstring>(L"needle ", matches[2].before);
        Assert::AreEqual<std::wstring>(L"", matches[2].after);
    }

    TEST_METHOD(CutsLongLinesBetweenCharacters)
    {
        const TestFolder folder;
        std::string umlauts;
        for (int count = 0; count < 500; ++count)
        {
            umlauts += "\xC3\xA4";
        }
        Put(folder.Path() / L"a.txt", umlauts + "x" + umlauts);
        const FolderOutcome outcome = Search({.folder = folder.Path().wstring(), .query = {"x"}});
        const FoundMatch& match = outcome.files.at(0).matches.at(0);
        Assert::AreEqual(std::wstring(30, L'\u00E4'), match.before);
        Assert::AreEqual(std::wstring(100, L'\u00E4'), match.after);
    }

    TEST_METHOD(FiltersAndSkips)
    {
        const TestFolder folder;
        const std::filesystem::path root = folder.Path();
        std::filesystem::create_directories(root / L"inner" / L"deep");
        std::filesystem::create_directories(root / L"hidden");
        SetFileAttributesW((root / L"hidden").c_str(), FILE_ATTRIBUTE_HIDDEN);
        Put(root / L"a.txt", "needle");
        Put(root / L"b.java", "needle");
        Put(root / L"inner" / L"deep" / L"c.TXT", "needle");
        Put(root / L"hidden" / L"d.txt", "needle");
        Put(root / L"binary.txt", std::string{"needle\0needle", 13});
        Put(root / L"wide.txt", std::string{"\xFF\xFEn\0e\0e\0d\0l\0e\0", 14});
        const auto names = [&](const wchar_t* filter) {
            return Search({.folder = root.wstring(), .query = {"needle"}, .filter = filter}).Names();
        };
        using Names = std::vector<std::wstring>;
        Assert::IsTrue(names(L"") == Names{L"a.txt", L"b.java", L"c.TXT", L"wide.txt"});
        Assert::IsTrue(names(L"*.txt") == Names{L"a.txt", L"c.TXT", L"wide.txt"});
        Assert::IsTrue(names(L".java, txt") == Names{L"a.txt", L"b.java", L"c.TXT", L"wide.txt"});
        Assert::IsTrue(names(L"a.*;w*") == Names{L"a.txt", L"wide.txt"});
        Assert::IsTrue(names(L"a.txt") == Names{L"a.txt"});
        Assert::IsTrue(names(L"cpp").empty());
    }

    TEST_METHOD(ReportsWhatCannotBeRead)
    {
        const TestFolder folder;
        Put(folder.Path() / L"a.txt", "needle");
        const std::filesystem::path locked = folder.Path() / L"locked.txt";
        Put(locked, "needle");
        const HANDLE lock = CreateFileW(locked.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        const FolderOutcome outcome = Search({.folder = folder.Path().wstring(), .query = {"needle"}});
        CloseHandle(lock);
        Assert::AreEqual<size_t>(1, outcome.files.size());
        Assert::AreEqual<size_t>(1, outcome.summary.unread.size());
        Assert::AreEqual(locked.wstring(), outcome.summary.unread[0].path);
        Assert::IsTrue(std::get<slipway::FileError>(outcome.summary.unread[0].reason).kind ==
                       slipway::FileErrorKind::InUse);
        const FolderOutcome missing =
            Search({.folder = (folder.Path() / L"missing").wstring(), .query = {"needle"}});
        Assert::AreEqual<size_t>(1, missing.summary.unread.size());
    }

    TEST_METHOD(SearchesOpenTextsInsteadOfFiles)
    {
        const TestFolder folder;
        const std::wstring path = (folder.Path() / L"a.txt").wstring();
        Put(path, "old");
        const auto text = std::make_shared<const std::string>("the needle");
        const FolderOutcome outcome =
            Search({.folder = folder.Path().wstring(), .query = {"needle"}, .openTexts = {{path, text, 7}}});
        Assert::AreEqual<uint64_t>(7, std::get<uint64_t>(outcome.files.at(0).state));
        Assert::IsTrue(
            Search({.folder = folder.Path().wstring(), .query = {"old"}, .openTexts = {{path, text, 7}}})
                .files.empty());
    }

    TEST_METHOD(EndsWithTooManyMatches)
    {
        const TestFolder folder;
        Put(folder.Path() / L"a.txt", std::string(MostFolderMatches + 1, 'x'));
        const FolderOutcome outcome = Search({.folder = folder.Path().wstring(), .query = {"x"}});
        Assert::IsTrue(outcome.summary.isCutOff);
        Assert::AreEqual(MostFolderMatches, outcome.summary.matches);
    }

    TEST_METHOD(ReplacesInFiles)
    {
        const TestFolder folder;
        const std::filesystem::path path = folder.Path() / L"a.txt";
        // With a byte order mark and mixed line endings, which both have to stay.
        Put(path, "\xEF\xBB\xBFone two\r\none\n");
        const FileMatches file = Search({.folder = folder.Path().wstring(), .query = {"one"}}).files.at(0);
        const slipway::FileStamp stamp = std::get<slipway::FileStamp>(file.state);
        const ReplaceOutcome outcome = ReplaceInFile(file.path, stamp, file.codePage, SearchEngine{{"one"}},
                                                     {file.matches[1].range}, "\xC3\xA4");
        Assert::IsTrue(std::holds_alternative<slipway::WrittenFile>(outcome));
        Assert::AreEqual<std::string>("\xEF\xBB\xBFone two\r\n\xC3\xA4\n", Get(path));
        // The same again: the file is not the one that was searched any more.
        Assert::IsTrue(std::get<ReplaceRefusal>(ReplaceInFile(file.path, stamp, file.codePage,
                                                              SearchEngine{{"one"}}, {file.matches[0].range},
                                                              "x")) == ReplaceRefusal::FileChanged);
        Assert::AreEqual<std::string>("\xEF\xBB\xBFone two\r\n\xC3\xA4\n", Get(path));
    }

    TEST_METHOD(DoesNotLoseCharactersWhenReplacing)
    {
        const TestFolder folder;
        const std::filesystem::path path = folder.Path() / L"a.txt";
        Put(path, "caf\xE9 one");
        const FileMatches file = Search({.folder = folder.Path().wstring(), .query = {"one"}}).files.at(0);
        const ReplaceOutcome outcome =
            ReplaceInFile(file.path, std::get<slipway::FileStamp>(file.state), file.codePage,
                          SearchEngine{{"one"}}, {file.matches[0].range}, "\xE6\x97\xA5");
        Assert::IsTrue(std::get<ReplaceRefusal>(outcome) == ReplaceRefusal::CharacterMissing);
        Assert::AreEqual<std::string>("caf\xE9 one", Get(path));
    }
};

} // namespace tystie::tests
