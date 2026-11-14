#include "engine/world/tiles.hpp"

#include <stdexcept>

namespace mm {

uint8_t TileRegistry::add(TileDefInput input) {
    if (defs_.size() >= 256) throw std::runtime_error("max. 256 Tile-Typen");
    if (byName_.count(input.name)) throw std::runtime_error("Tile existiert bereits: " + input.name);
    TileDef def;
    static_cast<TileDefInput&>(def) = std::move(input);
    def.id = uint8_t(defs_.size());
    def.castsShadow = def.shadow.value_or(def.opaque);
    solid[def.id] = def.solid;
    opaque[def.id] = def.opaque;
    shadow[def.id] = def.castsShadow;
    byName_[def.name] = def.id;
    defs_.push_back(std::move(def));
    return defs_.back().id;
}

uint8_t TileRegistry::id(const std::string& name) const {
    auto it = byName_.find(name);
    if (it == byName_.end()) throw std::runtime_error("Unbekanntes Tile: " + name);
    return it->second;
}

}  // namespace mm
