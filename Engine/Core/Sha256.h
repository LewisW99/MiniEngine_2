#pragma once

#include "EngineResult.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

namespace MiniEngineCrypto
{
    class Sha256
    {
    public:
        void Update(const void* data, const std::size_t size)
        {
            const auto* bytes = static_cast<const std::uint8_t*>(data);
            for (std::size_t index = 0; index < size; ++index)
            {
                m_Block[m_BlockSize++] = bytes[index];
                if (m_BlockSize == m_Block.size())
                {
                    Transform();
                    m_BitCount += 512;
                    m_BlockSize = 0;
                }
            }
        }

        [[nodiscard]] std::string Finish()
        {
            const std::uint64_t totalBits = m_BitCount + static_cast<std::uint64_t>(m_BlockSize) * 8ull;
            m_Block[m_BlockSize++] = 0x80u;
            if (m_BlockSize > 56)
            {
                while (m_BlockSize < m_Block.size()) m_Block[m_BlockSize++] = 0;
                Transform();
                m_BlockSize = 0;
            }
            while (m_BlockSize < 56) m_Block[m_BlockSize++] = 0;
            for (int shift = 56; shift >= 0; shift -= 8)
                m_Block[m_BlockSize++] = static_cast<std::uint8_t>((totalBits >> shift) & 0xffull);
            Transform();

            std::ostringstream output;
            output << std::hex << std::setfill('0');
            for (const std::uint32_t value : m_State) output << std::setw(8) << value;
            return output.str();
        }

    private:
        static constexpr std::array<std::uint32_t, 64> RoundConstants{
            0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
            0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
            0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
            0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
            0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
            0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
            0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
            0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
        };

        static std::uint32_t RotateRight(const std::uint32_t value, const unsigned amount)
        {
            return (value >> amount) | (value << (32u - amount));
        }

        void Transform()
        {
            std::array<std::uint32_t, 64> words{};
            for (std::size_t index = 0; index < 16; ++index)
            {
                const std::size_t offset = index * 4;
                words[index] = (static_cast<std::uint32_t>(m_Block[offset]) << 24u) |
                    (static_cast<std::uint32_t>(m_Block[offset + 1]) << 16u) |
                    (static_cast<std::uint32_t>(m_Block[offset + 2]) << 8u) |
                    static_cast<std::uint32_t>(m_Block[offset + 3]);
            }
            for (std::size_t index = 16; index < words.size(); ++index)
            {
                const std::uint32_t s0 = RotateRight(words[index - 15], 7) ^
                    RotateRight(words[index - 15], 18) ^ (words[index - 15] >> 3u);
                const std::uint32_t s1 = RotateRight(words[index - 2], 17) ^
                    RotateRight(words[index - 2], 19) ^ (words[index - 2] >> 10u);
                words[index] = words[index - 16] + s0 + words[index - 7] + s1;
            }

            std::uint32_t a = m_State[0], b = m_State[1], c = m_State[2], d = m_State[3];
            std::uint32_t e = m_State[4], f = m_State[5], g = m_State[6], h = m_State[7];
            for (std::size_t index = 0; index < words.size(); ++index)
            {
                const std::uint32_t sum1 = RotateRight(e, 6) ^ RotateRight(e, 11) ^ RotateRight(e, 25);
                const std::uint32_t choose = (e & f) ^ ((~e) & g);
                const std::uint32_t temporary1 = h + sum1 + choose + RoundConstants[index] + words[index];
                const std::uint32_t sum0 = RotateRight(a, 2) ^ RotateRight(a, 13) ^ RotateRight(a, 22);
                const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
                const std::uint32_t temporary2 = sum0 + majority;
                h = g; g = f; f = e; e = d + temporary1;
                d = c; c = b; b = a; a = temporary1 + temporary2;
            }
            m_State[0] += a; m_State[1] += b; m_State[2] += c; m_State[3] += d;
            m_State[4] += e; m_State[5] += f; m_State[6] += g; m_State[7] += h;
        }

        std::array<std::uint32_t, 8> m_State{
            0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
            0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u
        };
        std::array<std::uint8_t, 64> m_Block{};
        std::size_t m_BlockSize = 0;
        std::uint64_t m_BitCount = 0;
    };

    inline std::string Sha256Text(const std::string& text)
    {
        Sha256 hash;
        hash.Update(text.data(), text.size());
        return hash.Finish();
    }

    inline Result<std::string> Sha256File(const std::filesystem::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        if (!input.is_open())
            return Result<std::string>::Failure({ EngineErrorCode::Io, "Failed to open file for SHA-256", {}, path.generic_string() });
        Sha256 hash;
        std::array<char, 64 * 1024> buffer{};
        while (input.good())
        {
            input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            const std::streamsize count = input.gcount();
            if (count > 0) hash.Update(buffer.data(), static_cast<std::size_t>(count));
        }
        if (!input.eof())
            return Result<std::string>::Failure({ EngineErrorCode::Io, "Failed while hashing file", {}, path.generic_string() });
        return Result<std::string>::Success(hash.Finish());
    }
}
