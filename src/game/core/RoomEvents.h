#pragma once

#include <cstdint>
#include <string_view>

// What waits in some ordinary rooms to be tried: each asks for something, or may go wrong. What they do is in
// run/GameEvents.cpp; the words here
namespace hd {

    enum class RoomEvent : std::uint8_t {
        Spring,       // Heals and fills a flask, once
        BloodBasin,   // Health for souls, three times
        Urns,         // A hand in the dark, three times: souls, an item, a curse, or what lives inside
        FallenDelver, // Gear, or bait
        CrackedAnvil, // The weapon a level up, and a curse
        Scales,       // A common relic for the choice of a rarer one
        Nest,         // Burn it: souls, and the brood wakes
        CagedEcho,    // Freed, it shows the floor and wakes who hears it
        Count
    };
    inline constexpr int kRoomEventCount = int(RoomEvent::Count);

    enum class EventOutcome : std::uint8_t {
        Good,
        Souls,
        Item,
        Cursed,
        Ambush,
        Refused // It can't be done now; nothing is spent
    };

    struct RoomEventInfo {
        std::string_view model;  // The prop
        std::string_view prompt; // Says the price before it is paid
        int uses;
    };
    inline RoomEventInfo roomEventInfo(RoomEvent e) {
        switch (e) {
        case RoomEvent::Spring: return {"prop_event_spring", "Drink from the spring", 1};
        case RoomEvent::BloodBasin:
            return {"prop_event_basin", "Bleed into the basin: a fifth of your health for souls", 3};
        case RoomEvent::Urns: return {"prop_event_urns", "Reach into an urn", 3};
        case RoomEvent::FallenDelver: return {"prop_event_fallen", "Search the fallen delver", 1};
        case RoomEvent::CrackedAnvil:
            return {"prop_event_anvil", "Strike the cracked anvil: a better weapon, and a curse", 1};
        case RoomEvent::Scales: return {"prop_event_scales", "Weigh a common relic against a better one", 1};
        case RoomEvent::Nest: return {"prop_event_nest", "Burn the nest", 1};
        case RoomEvent::CagedEcho: return {"prop_event_cage", "Free the caged echo", 1};
        case RoomEvent::Count: break;
        }
        return {"", "", 0};
    }

    inline std::string_view roomEventSays(RoomEvent e, EventOutcome o) {
        if (o == EventOutcome::Refused) {
            switch (e) {
            case RoomEvent::BloodBasin: return "You have too little blood left to give";
            case RoomEvent::CrackedAnvil: return "Your weapon can't be made better";
            case RoomEvent::Scales: return "You carry no common relic to weigh";
            default: return "Nothing happens";
            }
        }
        switch (e) {
        case RoomEvent::Spring: return "The water is cold and clean. Your wounds close";
        case RoomEvent::BloodBasin: return "The basin drinks, and pays";
        case RoomEvent::Urns:
            return o == EventOutcome::Souls  ? "Souls, cold as coins"
                   : o == EventOutcome::Item ? "Something useful at the bottom"
                                             : "Something in there bites";
        case RoomEvent::FallenDelver:
            return o == EventOutcome::Ambush ? "It was bait" : "They won't need it any more";
        case RoomEvent::CrackedAnvil: return "The blade rings true. The crack laughs";
        case RoomEvent::Scales: return "The pans settle. Choose";
        case RoomEvent::Nest: return "It burns, and the brood comes";
        case RoomEvent::CagedEcho: return "It shows you the way, screaming";
        case RoomEvent::Count: break;
        }
        return "";
    }

} // namespace hd
