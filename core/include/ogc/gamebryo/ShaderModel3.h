// Turns the game's grass shaders (model 2, or 3 from a mod) into model 3 ones that read
// a plant from the vertex stream. Works on the compiled code; empty if there is
// something it does not know.
#pragma once

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace
{
    namespace shader
    {
        using Code = std::vector<unsigned long>;
        using Register = std::pair<unsigned, unsigned>;  // type, number
        enum : unsigned { kInput = 1, kConstant = 2, kTexture = 3, kPosition = 4, kColor = 5, kOutput = 6 };
        enum : unsigned { kDeclare = 0x1F, kSinCos = 0x25, kDefine = 0x51, kDefineInteger = 0x30, kDefineBool = 0x2F };
        constexpr unsigned long kEnd = 0xFFFF, kDeclareTwo = 0x0200001F, kRelative = 1 << 13;
        constexpr unsigned kPlants = 20;  // InstanceData, c20 on, in every grass shader
        // Multiplies the model's points. The place of the last of the 228 plants, which come
        // from the buffer now; Oblivion Reloaded uses those after it.
        constexpr unsigned kSize = 247;
        constexpr unsigned kSizeTemporary = 31;
        constexpr unsigned kUsagePosition = 0, kUsageTexture = 5, kUsageColor = 10;

        inline Register Of(unsigned long word)
        {
            return { unsigned((word >> 28 & 7) | (word >> 8 & 0x18)), unsigned(word & 0x7FF) };
        }
        inline unsigned long With(unsigned long word, unsigned type, unsigned number)
        {
            return (word & 0x8FFFE000ul) | 0x80000000ul | (type & 7ul) << 28 | (type & 0x18ul) << 8 | number;
        }

        struct Instruction
        {
            unsigned long code;
            Code words;
        };

        inline bool Split(const Code& code, std::vector<Instruction>& out)
        {
            for (std::size_t at = 1; at < code.size();) {
                const auto word = code[at];
                const auto operation = word & 0xFFFF;
                if (operation == kEnd) {
                    return true;
                }
                const std::size_t length = operation == 0xFFFE ? word >> 16 & 0x7FFF : word >> 24 & 15;
                if (at + 1 + length > code.size()) {
                    return false;
                }
                if (operation != 0xFFFE) {  // a comment
                    out.push_back({ word, Code(code.begin() + at + 1, code.begin() + at + 1 + length) });
                }
                at += 1 + length;
            }
            return false;
        }

        inline bool Defines(unsigned operation)
        {
            return operation == kDefine || operation == kDefineInteger || operation == kDefineBool;
        }

        inline Code Join(unsigned long version, const std::vector<Instruction>& first,
            const std::vector<Instruction>& second)
        {
            Code code{ version };
            for (const auto* list : { &first, &second }) {
                for (const auto& [word, words] : *list) {
                    code.push_back((word & ~0x0F000000ul) | static_cast<unsigned long>(words.size()) << 24);
                    code.insert(code.end(), words.begin(), words.end());
                }
            }
            code.push_back(kEnd);
            return code;
        }
    }

    inline shader::Code InstancedVertexShader(const shader::Code& game, unsigned usageIndex)
    {
        using namespace shader;
        std::vector<Instruction> all, head, body;
        if (game.empty() || game[0] >> 16 != 0xFFFE || !Split(game, all)) {
            return {};
        }
        const bool old = (game[0] >> 8 & 0xFF) < 3;
        unsigned plantInput = 0;
        Register position{ kInput, ~0u };
        for (const auto& [word, words] : all) {
            if ((word & 0xFFFF) == kDeclare && Of(words[1]).first == kInput) {
                if ((words[0] & 0xF001F) == kUsagePosition) {
                    position.second = Of(words[1]).second;
                }
                plantInput = std::max(plantInput, Of(words[1]).second + 1);
            }
        }
        std::map<Register, unsigned> outputs;
        bool reads = false;
        for (auto& [word, words] : all) {
            const unsigned operation = word & 0xFFFF;
            if (Defines(operation) || operation == kDeclare) {
                head.push_back({ word, words });
                continue;
            }
            Instruction changed{ word, {} };
            for (std::size_t i = 0; i < words.size(); ++i) {
                auto value = words[i];
                const auto from = Of(value);
                if (i != 0 && value & kRelative) {
                    // A plant: c20[a0]. The next word names the address register.
                    if (from != Register{ kConstant, kPlants } || i + 1 >= words.size()) {
                        return {};
                    }
                    value = With(value & ~kRelative, kInput, plantInput);
                    ++i;
                    reads = true;
                } else if (i != 0 && from == position) {
                    value = With(value, 0, kSizeTemporary);
                } else if (i != 0 && from == Register{ kConstant, kSize }) {
                    return {};
                } else if (old && i == 0 && from.first >= kPosition && from.first <= kOutput) {
                    const auto number = outputs.try_emplace(from, unsigned(outputs.size())).first->second;
                    value = With(value, kOutput, number);
                }
                changed.words.push_back(value);
            }
            if (old && operation == kSinCos) {
                changed.words.resize(2);  // model 3 needs no constants for it
            }
            body.push_back(std::move(changed));
        }
        if (!reads || position.second == ~0u) {
            return {};
        }
        // mul r31, position, c249
        body.insert(body.begin(), { 0x02000005, { With(0x000F0000, 0, kSizeTemporary),
            With(0x00E40000, kInput, position.second), With(0x00E40000, kConstant, kSize) } });
        head.push_back({ kDeclareTwo, { 0x80000000ul | kUsageTexture | usageIndex << 16, With(0x000F0000, kInput, plantInput) } });
        for (const auto& [from, number] : outputs) {
            const unsigned usage = from.first == kPosition ? kUsagePosition :
                from.first == kColor ? kUsageColor : kUsageTexture;
            if (from.first == kPosition && from.second != 0) {
                return {};  // fog or point size
            }
            head.push_back({ kDeclareTwo, { 0x80000000ul | usage | (from.first == kPosition ? 0 : from.second) << 16,
                With(0x000F0000, kOutput, number) } });
        }
        return Join(0xFFFE0300, head, body);
    }

    inline shader::Code PixelShaderModel3(const shader::Code& game)
    {
        using namespace shader;
        std::vector<Instruction> all, head, body;
        if (game.empty() || game[0] >> 16 != 0xFFFF || (game[0] >> 8 & 0xFF) != 2 || !Split(game, all)) {
            return {};
        }
        std::map<Register, unsigned> inputs;
        for (auto& [word, words] : all) {
            const unsigned operation = word & 0xFFFF;
            if (operation == kDeclare) {
                const auto from = Of(words[1]);
                if (from.first == kTexture || from.first == kInput) {
                    const auto number = inputs.try_emplace(from, unsigned(inputs.size())).first->second;
                    words[0] = 0x80000000ul | (from.first == kTexture ? kUsageTexture : kUsageColor) | from.second << 16;
                    words[1] = With(words[1], kInput, number);
                }
                head.push_back({ word, words });
            } else if (Defines(operation)) {
                head.push_back({ word, words });
            } else {
                for (std::size_t i = 1; i < words.size(); ++i) {
                    const auto found = inputs.find(Of(words[i]));
                    if (found != inputs.end()) words[i] = With(words[i], kInput, found->second);
                }
                if (operation == kSinCos) words.resize(2);
                body.push_back({ word, words });
            }
        }
        return Join(0xFFFF0300, head, body);
    }
}
