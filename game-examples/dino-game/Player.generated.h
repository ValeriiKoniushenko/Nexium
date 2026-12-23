/*
 * This code was generated automatically with
 * https://github.com/ValeriiKoniushenko/JustReflectMe
 *
 * DO NOT EDIT MANUALLY!
 * Your changes will be replaced next time
 */

// clang-format off
#include <array>
#include <concepts>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

template<>
struct R<Player>
{
    static constexpr std::string_view Name() { return "Player"; }
    static constexpr std::string_view FullName() { return "Player"; }
    static constexpr std::string_view ParentScope() { return ""; }
    static constexpr std::size_t GetFieldNumbers() { return 0; }
    static constexpr std::vector<RClassField> GetFields() {
        return {
		};
    }
    static constexpr std::unordered_map<std::string, RClassField> GetFieldsMap()
    {
        return RInternal::GetClassFieldsAsMap(GetFields());
    }

    // Declaration order; built once, so element addresses are stable for the program's lifetime.
    static const std::array<RClassField, 0>& GetFieldsArray()
    {
        static const std::array<RClassField, 0> fields{};
        return fields;
    }

    // Calls visitor(const RClassField&, FieldType&) per field in declaration order.
    // FieldType keeps the constness of `obj` and of the field declaration.
    template<class Self, class V>
        requires std::same_as<std::remove_const_t<Self>, Player>
    static void ForEachField([[maybe_unused]] Self& obj, [[maybe_unused]] V&& visitor)
    {
        [[maybe_unused]] const auto& fields = GetFieldsArray();

    }

    // Calls visitor(const RClassField&, std::integral_constant<FieldType T::*, &T::field>, setter)
    // per field in declaration order. `setter` is RNoSetter, or a captureless callable
    // void(T&, const FieldType&) generated from R::Meta(Setter = memberFunction).
    template<class V>
    static void ForEachMember([[maybe_unused]] V&& visitor)
    {
        [[maybe_unused]] const auto& fields = GetFieldsArray();

    }

    static constexpr std::size_t GetBaseNumbers() { return 1; }

    // Calls visitor(std::type_identity<Base>{}) per base listed in R_FRIEND, in that order.
    template<class V>
    static void ForEachBase([[maybe_unused]] V&& visitor)
    {
		visitor(std::type_identity<NX::SceneObj::RectangleAnimated>{});

    }

    template<IsResourceStreamImpl RImpl = RJsonResourceStream>
    static void Serialize(const Player& obj, RResourceStream<RImpl>& s, bool noSignals = false)
    {
        if (!noSignals)
        {
            _RTryCallPreSerialize<Player>(obj);
        }

		s.write(R<NX::SceneObj::RectangleAnimated>::Serialize<RImpl>(obj).getData());
        if (!noSignals)
        {
            _RTryCallPostSerialize<Player>(obj, s.logs());
        }
    }

    template<IsResourceStreamImpl RImpl = RJsonResourceStream>
    [[nodiscard]] static RResourceStream<RImpl> Serialize(const Player& obj, bool noSignals = false)
    {
        RResourceStream<RImpl> s;
        Serialize(obj, s, noSignals);
        return s;
    }

    template<IsResourceStreamImpl RImpl = RJsonResourceStream>
    static void Deserialize(const RResourceStream<RImpl>& s, Player& obj, bool noSignals = false)
    {
        if (!noSignals)
        {
            _RTryCallPreDeserialize<Player>(obj);
        }

		R<NX::SceneObj::RectangleAnimated>::Deserialize<RImpl>(s, obj, true);
        if (!noSignals)
        {
            _RTryCallPostDeserialize<Player>(obj, s.logs());
        }
    }

    static bool GetField([[maybe_unused]] Player& obj, [[maybe_unused]] const char* fieldName, const std::function<void(void*, const char*)>& onFound)
    {
        if (!onFound) return false;

		return false;
    }
}; // struct R<Player>
// clang-format on
