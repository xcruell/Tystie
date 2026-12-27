#include <filesystem>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Platform/LaunchRequest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace tystie::tests
{

TEST_CLASS(LaunchTests)
{
public:
    TEST_METHOD(ReadsFilesAndLine)
    {
        const auto request = LaunchRequest::Parse(
            LR"("C:\Program Files\Tystie.exe" --line 12 "D:\My files\Größe.txt" C:\a.txt)");
        Assert::AreEqual(size_t{12}, request.line.value());
        Assert::AreEqual(size_t{2}, request.files.size());
        Assert::AreEqual(LR"(D:\My files\Größe.txt)", request.files[0].c_str());
        Assert::AreEqual(LR"(C:\a.txt)", request.files[1].c_str());
        Assert::IsTrue(LaunchRequest{} == LaunchRequest::Parse(L"Tystie.exe"));
    }

    TEST_METHOD(CompletesRelativePaths)
    {
        const auto request = LaunchRequest::Parse(L"Tystie.exe notes.txt");
        Assert::AreEqual((std::filesystem::current_path() / L"notes.txt").c_str(), request.files[0].c_str());
    }

    TEST_METHOD(TakesEverythingBehindTheDashesAsFiles)
    {
        const auto request = LaunchRequest::Parse(LR"(Tystie.exe -- C:\a.txt --line 3)");
        Assert::AreEqual(size_t{3}, request.files.size());
        Assert::IsFalse(request.line.has_value());
    }

    TEST_METHOD(DoesNotHideWrongOptions)
    {
        for (const wchar_t* commandLine :
             {L"Tystie.exe --line x", L"Tystie.exe --line 0", L"Tystie.exe --line"})
        {
            const auto request = LaunchRequest::Parse(commandLine);
            Assert::IsFalse(request.line.has_value());
            Assert::IsFalse(request.files.empty());
        }
    }

    TEST_METHOD(SurvivesTheWayToTheOtherInstance)
    {
        for (const LaunchRequest& request :
             {LaunchRequest{}, LaunchRequest{{LR"(C:\a b.txt)", LR"(\\server\share\你好.txt)"}, 7}})
        {
            Assert::IsTrue(request == LaunchRequest::FromMessage(request.ToMessage()));
        }
        Assert::IsFalse(LaunchRequest::FromMessage({}).has_value());
        Assert::IsFalse(LaunchRequest::FromMessage({L"nonsense"}).has_value());
    }
};

} // namespace tystie::tests
