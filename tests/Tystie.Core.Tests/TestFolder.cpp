#include "TestFolder.h"

#include <format>
#include <fstream>
#include <string>

#include <Windows.h>
#include <objbase.h>
#include <CppUnitTest.h>
#include <wil/result.h>

namespace tystie::tests
{

TestFolder::TestFolder()
{
    GUID id{};
    THROW_IF_FAILED(CoCreateGuid(&id));
    wchar_t name[39]{};
    THROW_HR_IF(E_UNEXPECTED, StringFromGUID2(id, name, ARRAYSIZE(name)) == 0);

    m_path = std::filesystem::temp_directory_path() / L"TystieTest" / name;
    // The random name guarantees that we never adopt, and later delete, an existing folder.
    THROW_HR_IF(HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS), !std::filesystem::create_directories(m_path));
}

TestFolder::~TestFolder()
{
    std::error_code error;
    std::filesystem::remove_all(m_path, error);
    if (error)
    {
        // A destructor must not throw, but a leftover folder has to be noticed.
        Microsoft::VisualStudio::CppUnitTestFramework::Logger::WriteMessage(
            std::format(L"Could not remove test folder {} (error {})", m_path.wstring(), error.value())
                .c_str());
    }
}

const std::filesystem::path& TestFolder::Path() const noexcept
{
    return m_path;
}

void Put(const std::filesystem::path& path, std::string_view bytes)
{
    std::ofstream file{path, std::ios::binary};
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    Microsoft::VisualStudio::CppUnitTestFramework::Assert::IsTrue(file.good());
}

std::string Get(const std::filesystem::path& path)
{
    std::ifstream file{path, std::ios::binary};
    Microsoft::VisualStudio::CppUnitTestFramework::Assert::IsTrue(file.good());
    return {std::istreambuf_iterator{file}, {}};
}

} // namespace tystie::tests
