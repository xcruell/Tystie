#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

#include <Windows.h>
#include <CppUnitTest.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Documents/DocumentLoader.h"
#include "Slipway.Core/Operations/SafeFileWriter.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace std::string_literals;
using slipway::FileErrorKind;

namespace tystie::tests
{

namespace
{

void Put(const std::filesystem::path& path, std::string_view bytes)
{
    std::ofstream file{path, std::ios::binary};
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    Assert::IsTrue(file.good());
}

std::string Get(const std::filesystem::path& path)
{
    std::ifstream file{path, std::ios::binary};
    Assert::IsTrue(file.good());
    return {std::istreambuf_iterator{file}, {}};
}

slipway::Result<LoadedDocument> Load(const std::filesystem::path& path,
                                     std::optional<unsigned> codePage = std::nullopt)
{
    return LoadDocument(path, codePage, [](double) {}, {});
}

size_t CountFiles(const std::filesystem::path& folder)
{
    return static_cast<size_t>(std::ranges::distance(std::filesystem::directory_iterator{folder}));
}

} // namespace

TEST_CLASS(DocumentFileTests)
{
public:
    TEST_METHOD(OpeningAndSavingKeepsEveryByte)
    {
        const TestFolder folder;
        for (const std::string& bytes :
             {""s, "a\r\nb\nc\rd"s, "\xEF\xBB\xBF\xC3\xA4\n"s, "\xE4\xF6\xFC"s, "\xFF\xFE\xE4\0\n\0"s,
              "\xFE\xFF\0\xE4"s, "a\0b"s, "no line feed at the end"s, "\n\n\n"s, "\x81\x8D"s})
        {
            const auto path = folder.Path() / L"Größe 你好.txt";
            Put(path, bytes);
            const auto loaded = Load(path);
            Assert::IsTrue(loaded.HasValue());
            const EncodedText encoded = Encode(loaded.Value().text, loaded.Value().encoding);
            Assert::IsTrue(slipway::WriteFileSafely(path, encoded.bytes, loaded.Value().stamp).HasValue());
            Assert::IsTrue(bytes == Get(path));
        }
        Assert::AreEqual(size_t{1}, CountFiles(folder.Path()));
    }

    TEST_METHOD(WorksWithLongPaths)
    {
        const TestFolder folder;
        std::filesystem::path path = folder.Path();
        for (int depth = 0; depth < 4; ++depth)
        {
            path /= std::wstring(80, L'a');
            Assert::IsTrue(CreateDirectoryW((L"\\\\?\\" + path.wstring()).c_str(), nullptr));
        }
        path /= L"file.txt";
        Assert::IsTrue(slipway::WriteFileSafely(path, "first", std::nullopt).HasValue());
        const auto loaded = Load(path);
        Assert::AreEqual("first"s, loaded.Value().text);
        Assert::IsTrue(slipway::WriteFileSafely(path, "second", loaded.Value().stamp).HasValue());
        Assert::AreEqual("second"s, Load(path).Value().text);
        // The folder cannot remove such paths by itself.
        std::filesystem::remove_all(L"\\\\?\\" + (folder.Path() / std::wstring(80, L'a')).wstring());
    }

    TEST_METHOD(ReportsWhatCannotBeRead)
    {
        const TestFolder folder;
        Assert::IsTrue(FileErrorKind::NotFound == Load(folder.Path() / L"missing.txt").Error().kind);
        Assert::IsTrue(FileErrorKind::AccessDenied == Load(folder.Path()).Error().kind);
        const auto path = folder.Path() / L"file.txt";
        Put(path, "gr\xFC");
        Assert::IsTrue(FileErrorKind::Damaged == Load(path, TextEncoding::Utf8).Error().kind);
        Put(path, "\xFF\xFEH");
        Assert::IsTrue(FileErrorKind::Damaged == Load(path).Error().kind);
        const wil::unique_hfile owner{CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                                                  FILE_ATTRIBUTE_NORMAL, nullptr)};
        Assert::IsTrue(FileErrorKind::InUse == Load(path).Error().kind);
    }

    TEST_METHOD(ReadsAFileThatIsStillBeingWritten)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"file.log";
        const wil::unique_hfile writer{CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                                   CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr)};
        DWORD written = 0;
        Assert::IsTrue(WriteFile(writer.get(), "line\n", 5, &written, nullptr));
        Assert::AreEqual("line\n"s, Load(path).Value().text);
    }

    TEST_METHOD(CanBeCancelled)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"file.txt";
        Put(path, "text");
        std::stop_source source;
        source.request_stop();
        const auto loaded = LoadDocument(path, std::nullopt, [](double) {}, source.get_token());
        Assert::IsTrue(FileErrorKind::Cancelled == loaded.Error().kind);
    }
};

} // namespace tystie::tests
