#pragma once
#include <cstdint>
#include <string>

namespace game {

struct EventDef;
enum class EventOutcome : uint8_t;

/** What an event leaves behind at its place for some minutes: seen by everybody, felt by whoever stands in it. */
enum class TraceKind : uint8_t { None, Feast, Repaired, Guarded, Fire, Steam, Spores, Curse, Rift, Camp, Wreck, Count };

const char* traceName(TraceKind kind);
bool parseTraceKind(const std::string& name, TraceKind& out);
/** `theme` is the id of the event's enemy theme, empty without one. */
TraceKind traceOf(const EventDef& def, const std::string& theme, EventOutcome outcome);
bool traceHarms(TraceKind kind);
float traceReach(TraceKind kind);
const char* traceNews(TraceKind kind);

/** What a faction puts up in a place it has taken: on house walls, and one standard in the middle. */
inline constexpr const char* FACTION_SIGNS[] = {"banner", "fixture", "standard"};
std::string factionSign(const std::string& faction, const std::string& piece);

}
