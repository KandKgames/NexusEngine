#pragma once
#include <algorithm>
#include <concepts>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <typeindex>
#include <vector>

namespace nexus {
struct Entity {
    std::uint32_t index{}, generation{};
    explicit operator bool() const { return generation != 0; }
    std::uint64_t id() const { return (std::uint64_t(generation) << 32) | index; }
    bool operator==(const Entity&) const = default;
};
static_assert(sizeof(Entity) == 8);

template <class T>
concept Component =
    std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T> && std::copyable<T> &&
    !std::same_as<T, bool> && std::same_as<T, std::remove_cvref_t<T>>;

/// Single-writer world. Structural mutations invalidate component pointers.
/// During each(), queue structural changes in the caller and apply afterwards.
class World {
    using Key = std::type_index;
    using Signature = std::vector<Key>;
    struct Storage {
        virtual ~Storage() = default;
        virtual std::unique_ptr<Storage> empty() const = 0;
        virtual void copyTo(std::size_t row, Storage& dest) const = 0;
        virtual void erase(std::size_t row) = 0;
    };
    template <Component T> struct Column final : Storage {
        std::vector<T> data;
        std::unique_ptr<Storage> empty() const override { return std::make_unique<Column>(); }
        void copyTo(std::size_t row, Storage& dest) const override {
            static_cast<Column&>(dest).data.push_back(data[row]);
        }
        void erase(std::size_t row) override {
            data[row] = data.back();
            data.pop_back();
        }
    };
    struct Table {
        std::map<Key, std::unique_ptr<Storage>> columns;
        std::vector<Entity> ids;
        template <Component T> auto& values() {
            return static_cast<Column<T>&>(*columns.find(typeid(T))->second).data;
        }
    };
    struct Slot {
        Table* table{};
        std::size_t row{};
        std::uint32_t generation{1};
    };
    std::vector<Slot> slots;
    std::vector<std::uint32_t> freeIndices;
    std::map<Signature, Table> tables;
    unsigned iterations{};
    void erase(Table& t, std::size_t row) {
        // Keep all component columns and the moved entity's reverse mapping in sync.
        for (auto& [key, column] : t.columns)
            column->erase(row);
        t.ids[row] = t.ids.back();
        slots[t.ids[row].index].row = row;
        t.ids.pop_back();
    }
    template <Component T> bool change(Entity e, const T* addition) {
        if (iterations || !alive(e))
            return false;
        auto& slot = slots[e.index];
        auto& src = *slot.table;
        if (src.columns.contains(typeid(T)) == (addition != nullptr))
            return false;
        Signature keys;
        for (auto& [key, col] : src.columns)
            if (key != typeid(T))
                keys.push_back(key);
        if (addition)
            keys.emplace_back(typeid(T));
        std::ranges::sort(keys);
        auto [it, fresh] = tables.try_emplace(keys);
        auto& dst = it->second;
        if (fresh) {
            for (auto& [key, col] : src.columns)
                if (key != typeid(T))
                    dst.columns[key] = col->empty();
            if (addition)
                dst.columns[typeid(T)] = std::make_unique<Column<T>>();
        }
        if (addition)
            dst.values<T>().push_back(*addition);
        for (auto& [key, col] : src.columns)
            if (key != typeid(T))
                col->copyTo(slot.row, *dst.columns.find(key)->second);
        erase(src, slot.row);
        slot.table = &dst;
        slot.row = dst.ids.size();
        dst.ids.push_back(e);
        return true;
    }

  public:
    World() = default;
    World(const World&) = delete;
    World& operator=(const World&) = delete;
    bool alive(Entity e) const {
        return e.index < slots.size() && slots[e.index].table &&
               slots[e.index].generation == e.generation;
    }
    /// Create directly in the target archetype. Duplicate types return an invalid ID.
    template <Component... Ts> Entity create(Ts... components) {
        if (iterations)
            return {};
        Signature keys{Key(typeid(Ts))...};
        std::ranges::sort(keys);
        if (std::adjacent_find(keys.begin(), keys.end()) != keys.end())
            return {};
        auto [it, fresh] = tables.try_emplace(keys);
        auto& t = it->second;
        if (fresh)
            ((t.columns[typeid(Ts)] = std::make_unique<Column<Ts>>()), ...);
        if (freeIndices.empty()) {
            if (slots.size() >= UINT32_MAX)
                return {};
            freeIndices.push_back(static_cast<std::uint32_t>(slots.size()));
            slots.emplace_back();
        }
        auto index = freeIndices.back();
        freeIndices.pop_back();
        auto& s = slots[index];
        s.table = &t;
        s.row = t.ids.size();
        Entity e{index, s.generation};
        t.ids.push_back(e);
        (t.values<Ts>().push_back(components), ...);
        return e;
    }
    bool destroy(Entity e) {
        if (iterations || !alive(e))
            return false;
        auto& s = slots[e.index];
        erase(*s.table, s.row);
        s.table = nullptr;
        if (++s.generation != 0)
            freeIndices.push_back(e.index);
        return true;
    }
    template <Component T> bool add(Entity e, T value) { return change<T>(e, &value); }
    template <Component T> bool remove(Entity e) { return change<T>(e, nullptr); }
    template <Component T> T* get(Entity e) {
        if (!alive(e))
            return nullptr;
        auto& s = slots[e.index];
        return s.table->columns.contains(typeid(T)) ? &s.table->values<T>()[s.row] : nullptr;
    }
    /// Resolve typed columns once per matching archetype.
    template <Component... Ts, class F> void each(F&& fn) {
        struct Guard {
            unsigned& depth;
            ~Guard() { --depth; }
        } guard{iterations};
        ++iterations;
        for (auto& [keys, t] : tables) {
            if (!(t.columns.contains(typeid(Ts)) && ...))
                continue;
            [&](auto&... arrays) {
                for (std::size_t i = 0; i < t.ids.size(); ++i)
                    std::invoke(fn, Entity(t.ids[i]), arrays[i]...);
            }(t.values<Ts>()...);
        }
    }
};
} // namespace nexus
