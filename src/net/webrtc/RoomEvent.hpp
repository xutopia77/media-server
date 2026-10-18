#ifndef ROOM_EVENT_HPP
#define ROOM_EVENT_HPP

#include <string>
#include "json.hpp"

namespace nsMedia {

using json = nlohmann::json;

enum class RoomEventType {
    UserJoin,
    UserLeave,
    PublishStart,
    PublishStop,
    SubscribeStart,
    SubscribeStop
};

struct RoomEvent {
    RoomEventType type;
    std::string roomId;
    std::string uid;
    json data;
    
    RoomEvent() = default;
    RoomEvent(RoomEventType t, const std::string& room, const std::string& user, const json& d = json::object())
        : type(t), roomId(room), uid(user), data(d) {}
};

class IRoomEventListener {
public:
    virtual ~IRoomEventListener() = default;
    virtual void onRoomEvent(const RoomEvent& event) = 0;
};

} // namespace nsMedia

#endif
