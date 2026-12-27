#include "Language/Texts.h"

#include <wil/result.h>

#include "Slipway.Core/Language/Language.h"

namespace tystie
{

const Texts& CurrentTexts() noexcept
{
    using enum slipway::LanguageId;
    switch (slipway::CurrentLanguage().id)
    {
    case English:
        return tystie::English;
    case German:
        return tystie::German;
    case Spanish:
        return tystie::Spanish;
    case French:
        return tystie::French;
    case Italian:
        return tystie::Italian;
    case Portuguese:
        return tystie::Portuguese;
    case Russian:
        return tystie::Russian;
    case Chinese:
        return tystie::Chinese;
    case Japanese:
        return tystie::Japanese;
    case Korean:
        return tystie::Korean;
    case Polish:
        return tystie::Polish;
    case Dutch:
        return tystie::Dutch;
    case Turkish:
        return tystie::Turkish;
    case Ukrainian:
        return tystie::Ukrainian;
    case Swedish:
        return tystie::Swedish;
    case Czech:
        return tystie::Czech;
    case Norwegian:
        return tystie::Norwegian;
    case Finnish:
        return tystie::Finnish;
    case Romanian:
        return tystie::Romanian;
    case Indonesian:
        return tystie::Indonesian;
    case Vietnamese:
        return tystie::Vietnamese;
    case Hungarian:
        return tystie::Hungarian;
    }
    FAIL_FAST();
}

} // namespace tystie
