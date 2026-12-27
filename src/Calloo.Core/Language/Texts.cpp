#include "Language/Texts.h"

#include <wil/result.h>

#include "Slipway.Core/Language/Language.h"

namespace calloo
{

const Texts& CurrentTexts() noexcept
{
    using enum slipway::LanguageId;
    switch (slipway::CurrentLanguage().id)
    {
    case English:
        return calloo::English;
    case German:
        return calloo::German;
    case Spanish:
        return calloo::Spanish;
    case French:
        return calloo::French;
    case Italian:
        return calloo::Italian;
    case Portuguese:
        return calloo::Portuguese;
    case Russian:
        return calloo::Russian;
    case Chinese:
        return calloo::Chinese;
    case Japanese:
        return calloo::Japanese;
    case Korean:
        return calloo::Korean;
    case Polish:
        return calloo::Polish;
    case Dutch:
        return calloo::Dutch;
    case Turkish:
        return calloo::Turkish;
    case Ukrainian:
        return calloo::Ukrainian;
    case Swedish:
        return calloo::Swedish;
    case Czech:
        return calloo::Czech;
    case Norwegian:
        return calloo::Norwegian;
    case Finnish:
        return calloo::Finnish;
    case Romanian:
        return calloo::Romanian;
    case Indonesian:
        return calloo::Indonesian;
    case Vietnamese:
        return calloo::Vietnamese;
    case Hungarian:
        return calloo::Hungarian;
    }
    FAIL_FAST();
}

} // namespace calloo
