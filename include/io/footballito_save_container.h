#pragma once

// FOOTBALLITO_SAVE_CONTAINER_V1_1454Q14H79
// Contenedor textual V1, datos interiores de la serializacion V19.
// SHA-256 detecta alteraciones accidentales; no es cifrado ni autenticacion.

#include <array>
#include <cstdint>
#include <iomanip>
#include <istream>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

namespace footballito_save_container {

inline bool isContainerPath(const std::string& path) {
    constexpr const char* extension = ".footballito";
    constexpr std::size_t length = 12;
    if (path.size() < length) return false;
    for (std::size_t i = 0; i < length; ++i) {
        char ch = path[path.size() - length + i];
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        if (ch != extension[i]) return false;
    }
    return true;
}

inline std::uint32_t rightRotate(std::uint32_t x, unsigned shift) {
    return (x >> shift) | (x << (32 - shift));
}

inline std::string sha256(const std::string& content) {
    static constexpr std::array<std::uint32_t, 64> k = {{
        0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
        0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
        0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
        0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
        0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
        0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
        0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
        0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
    }};
    std::array<std::uint32_t, 8> state = {{
        0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
        0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u
    }};
    std::vector<std::uint8_t> bytes;
    // Reservar tambien el separador, hasta 63 ceros y los 8 bytes de longitud.
    bytes.reserve(content.size() + 72);
    bytes.insert(bytes.end(), content.begin(), content.end());
    const std::uint64_t bitLength = static_cast<std::uint64_t>(bytes.size()) * 8u;
    bytes.push_back(0x80u);
    while ((bytes.size() % 64) != 56) bytes.push_back(0);
    for (int i = 7; i >= 0; --i) bytes.push_back(static_cast<std::uint8_t>(bitLength >> (i * 8)));

    for (std::size_t start = 0; start < bytes.size(); start += 64) {
        std::uint32_t w[64] = {};
        for (unsigned i = 0; i < 16; ++i) {
            const std::size_t p = start + i * 4;
            w[i] = (static_cast<std::uint32_t>(bytes[p]) << 24) |
                   (static_cast<std::uint32_t>(bytes[p + 1]) << 16) |
                   (static_cast<std::uint32_t>(bytes[p + 2]) << 8) |
                   static_cast<std::uint32_t>(bytes[p + 3]);
        }
        for (unsigned i = 16; i < 64; ++i) {
            const std::uint32_t x = w[i - 15];
            const std::uint32_t y = w[i - 2];
            const std::uint32_t s0 = rightRotate(x,7) ^ rightRotate(x,18) ^ (x >> 3);
            const std::uint32_t s1 = rightRotate(y,17) ^ rightRotate(y,19) ^ (y >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        std::uint32_t a=state[0], b=state[1], c=state[2], d=state[3];
        std::uint32_t e=state[4], f=state[5], g=state[6], h=state[7];
        for (unsigned i = 0; i < 64; ++i) {
            const std::uint32_t s1 = rightRotate(e,6) ^ rightRotate(e,11) ^ rightRotate(e,25);
            const std::uint32_t choose = (e & f) ^ (~e & g);
            const std::uint32_t t1 = h + s1 + choose + k[i] + w[i];
            const std::uint32_t s0 = rightRotate(a,2) ^ rightRotate(a,13) ^ rightRotate(a,22);
            const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t t2 = s0 + majority;
            h=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        state[0]+=a; state[1]+=b; state[2]+=c; state[3]+=d;
        state[4]+=e; state[5]+=f; state[6]+=g; state[7]+=h;
    }
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (auto value : state) out << std::setw(8) << value;
    return out.str();
}

inline bool write(std::ostream& file, const std::string& payload) {
    constexpr std::size_t kMaxPayload = 128u * 1024u * 1024u;
    if (payload.empty() || payload.size() > kMaxPayload) return false;
    file << "FOOTBALLITO 1\nLENGTH " << payload.size()
         << "\nSHA256 " << sha256(payload) << "\n\n";
    file.write(payload.data(), static_cast<std::streamsize>(payload.size()));
    return file.good();
}

inline bool read(std::istream& file, std::string& payload) {
    constexpr std::uint64_t kMaxPayload = 128u * 1024u * 1024u;
    std::string magic, lengthLine, hashLine, blank;
    if (!std::getline(file, magic) || magic != "FOOTBALLITO 1" ||
        !std::getline(file, lengthLine) || !std::getline(file, hashLine) ||
        !std::getline(file, blank) || !blank.empty()) return false;
    if (lengthLine.rfind("LENGTH ", 0) != 0 || lengthLine.size() <= 7 ||
        hashLine.rfind("SHA256 ", 0) != 0 || hashLine.size() != 71) return false;
    std::uint64_t length = 0;
    for (std::size_t i = 7; i < lengthLine.size(); ++i) {
        const char ch = lengthLine[i];
        if (ch < '0' || ch > '9') return false;
        length = length * 10u + static_cast<unsigned>(ch - '0');
        if (length > kMaxPayload) return false;
    }
    if (length == 0) return false;
    for (std::size_t i = 7; i < hashLine.size(); ++i) {
        const char ch = hashLine[i];
        if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'))) return false;
    }
    payload.assign(static_cast<std::size_t>(length), '\0');
    file.read(&payload[0], static_cast<std::streamsize>(length));
    if (file.gcount() != static_cast<std::streamsize>(length)) return false;
    if (file.peek() != std::char_traits<char>::eof() || !file.eof()) return false;
    return sha256(payload) == hashLine.substr(7);
}

}  // namespace footballito_save_container