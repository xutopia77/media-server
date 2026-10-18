#ifndef UUID_H
#define UUID_H
// #include <boost/uuid/uuid.hpp>            // uuid class
// #include <boost/uuid/uuid_generators.hpp> // generators
// #include <boost/uuid/uuid_io.hpp>         // streaming operators etc.

// inline std::string make_uuid() {
//     boost::uuids::uuid uuid = boost::uuids::random_generator()();
//     char uuid_sz[128];
//     int len = 0;

//     for (size_t i = 0; i < sizeof(uuid.data); i++) {
//         len += snprintf(uuid_sz + len, sizeof(uuid_sz), "%02x", uuid.data[i]);
//     }
    
//     return std::string((char*)uuid_sz, strlen(uuid_sz));
// }




#include <iostream>
#include <random>
#include <array>
#include <sstream>
#include <iomanip>
#include <string>
#include <chrono>

namespace nsUuid {



class UUID {
public:
    UUID() : data(generateUUID()) {}

    std::string str() const {
        std::ostringstream oss;
        oss << std::hex << std::setfill('0');
        for (size_t i = 0; i < 16; ++i) {
            if (i == 4 || i == 6 || i == 8 || i == 10) {
                oss << '-';
            }
            oss << std::setw(2) << static_cast<int>(data[i]);
        }
        return oss.str();
    }

private:
    std::array<unsigned char, 16> data;

    static std::array<unsigned char, 16> generateUUID() {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, 255);

        std::array<unsigned char, 16> uuid;
        for (size_t i = 0; i < 16; ++i) {
            uuid[i] = static_cast<unsigned char>(dis(gen));
        }

        // Set the version (4) and variant (2) bits
        uuid[6] = (uuid[6] & 0x0F) | 0x40; // Version 4
        uuid[8] = (uuid[8] & 0x3F) | 0x80; // Variant 2

        return uuid;
    }
};
}
inline std::string make_uuid() {
    // char uuid_sz[128];
    // int len = 0;
    nsUuid::UUID uuid;
    return  uuid.str();
    // for (size_t i = 0; i < sizeof(uuid.data); i++) {
    //     len += snprintf(uuid_sz + len, sizeof(uuid_sz), "%02x", uuid.data[i]);
    // }
    
    // return std::string((char*)uuid_sz, strlen(uuid_sz));
}

inline std::string make_uuid16(){
    std::chrono::steady_clock::duration d = std::chrono::steady_clock::now().time_since_epoch();
    std::chrono::microseconds mil = std::chrono::duration_cast<std::chrono::microseconds>(d);
    auto i = int64_t(mil.count());
    return std::to_string(i);    
}

#endif//UUID_H

