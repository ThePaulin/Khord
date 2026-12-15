#pragma once

#include "engine/Orchestration.h"
#include <memory>

namespace khord
{
using NoteEdit = std::shared_ptr<const std::vector<orchestration::Note>>;
inline constexpr std::size_t maxEditedNotes = orchestration::maxNotes * 4;
}

namespace khord::preview
{
struct Routing
{
    bool perVoice = false;
    int shared = 1;
    std::array<int, 15> channels {1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16};
    int channel(std::size_t lane) const { return perVoice ? channels[lane] : shared; }
    bool operator==(const Routing& other) const
    {
        return perVoice == other.perVoice && shared == other.shared && channels == other.channels;
    }
};

}
