#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace tystie::tests
{

// A fresh, empty folder below %TEMP%\TystieTest that is removed again at the end of the test.
// Tests must not touch files anywhere else.
class TestFolder
{
public:
    TestFolder();
    ~TestFolder();
    TestFolder(const TestFolder&) = delete;
    TestFolder& operator=(const TestFolder&) = delete;

    [[nodiscard]] const std::filesystem::path& Path() const noexcept;

private:
    std::filesystem::path m_path;
};

void Put(const std::filesystem::path& path, std::string_view bytes);
[[nodiscard]] std::string Get(const std::filesystem::path& path);

} // namespace tystie::tests
