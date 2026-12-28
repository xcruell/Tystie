#include "Search/SearchTypes.h"

#include <wil/result.h>

#include "Language/Texts.h"

namespace tystie
{

std::wstring SearchProblem::Message() const
{
    const Texts& texts = CurrentTexts();
    switch (kind)
    {
    case Kind::UnclosedGroup:
        return std::wstring{texts.unclosedGroup()};
    case Kind::UnexpectedParenthesis:
        return texts.unexpectedParenthesis(character);
    case Kind::UnclosedSet:
        return std::wstring{texts.unclosedSet()};
    case Kind::NothingToRepeat:
        return texts.nothingToRepeat(character);
    case Kind::InvalidPattern:
        return texts.invalidPattern(character);
    case Kind::InvalidReplacement:
        return texts.invalidReplacement(character);
    case Kind::TooExpensive:
        return std::wstring{texts.patternTooExpensive()};
    }
    FAIL_FAST();
}

} // namespace tystie
