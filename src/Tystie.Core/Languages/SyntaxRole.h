#pragma once

#include <array>
#include <utility>

namespace tystie
{

// What a piece of text means in its language. Decides about its color.
enum class SyntaxRole
{
    Text,
    Keyword,
    Type,
    Function,
    String,
    Number,
    Comment,
    Operator,
    Preprocessor,
    Tag,
    Attribute,
    Warning,
    Error,
};

// As they are called in the files of assets.
inline constexpr std::array<std::pair<SyntaxRole, const wchar_t*>, 13> SyntaxRoleNames{{
    {SyntaxRole::Text, L"text"},
    {SyntaxRole::Keyword, L"keyword"},
    {SyntaxRole::Type, L"type"},
    {SyntaxRole::Function, L"function"},
    {SyntaxRole::String, L"string"},
    {SyntaxRole::Number, L"number"},
    {SyntaxRole::Comment, L"comment"},
    {SyntaxRole::Operator, L"operator"},
    {SyntaxRole::Preprocessor, L"preprocessor"},
    {SyntaxRole::Tag, L"tag"},
    {SyntaxRole::Attribute, L"attribute"},
    {SyntaxRole::Warning, L"warning"},
    {SyntaxRole::Error, L"error"},
}};

} // namespace tystie
