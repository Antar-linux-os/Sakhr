#pragma once

#include <QString>

namespace sakhr {

// What the tray glyphs are meant to say: is there a network, how good is it,
// and how loud is the sound. Everything here is read from the machine, never
// assumed; a value the machine will not answer for stays unknown and the panel
// draws the glyph as unknown rather than looking alive.
struct TrayState
{
    bool knownNetwork = false; // we could read /sys/class/net at all
    bool online = false;       // a link is up
    int wifiBars = -1;         // 1..4 for wireless, -1 for wired or unknown
    QString networkName;

    bool knownVolume = false; // something answered for the sound card
    int volume = -1;          // 0..150, -1 when unknown
    bool muted = false;
};

class SystemState
{
public:
    static TrayState read();
};

} // namespace sakhr
