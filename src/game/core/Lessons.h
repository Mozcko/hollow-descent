#pragma once

#include <cstdint>
#include <string_view>

// What the tablets of the first floor teach (RunConfig::lessons): reading one sets it as the goal, and doing
// it against a creature learns it. {Action} in a text is the key of that action, put in by the view.
namespace hd {

    enum class Lesson : std::uint8_t {
        Dodge,
        Block,
        Parry,
        Backstab,
        Count
    };
    inline constexpr int kLessonCount = int(Lesson::Count);
    inline constexpr int kLessonSouls = 25; // For learning one

    struct LessonInfo {
        std::string_view title;
        std::string_view text;
        std::string_view goal; // While it is being learnt
    };
    inline LessonInfo lessonInfo(Lesson lesson) {
        switch (lesson) {
        case Lesson::Dodge:
            return {"The First Lesson",
                    "Every blow announces itself. When it comes, roll with {Roll}: for a "
                    "moment nothing touches you, even if you roll through it.",
                    "Roll through a blow with {Roll}"};
        case Lesson::Block:
            return {"The Second Lesson",
                    "Hold {Block} and face the blow. Your guard spends stamina instead "
                    "of blood; with none left, it breaks.",
                    "Block a blow, holding {Block}"};
        case Lesson::Parry:
            return {"The Third Lesson",
                    "Holding {Block}, strike with {Light} just as the blow lands. The "
                    "creature is left open: your next blow will hurt three times over.",
                    "Parry: hold {Block} and press {Light} as the blow lands"};
        case Lesson::Backstab:
            return {"The Last Lesson",
                    "What has not seen you can be ended from behind. Walk up to its back "
                    "and strike with {Light}.",
                    "Strike a creature from behind with {Light}"};
        case Lesson::Count: break;
        }
        return {"", "", ""};
    }

} // namespace hd
