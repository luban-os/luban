// luban.ipc.ends: a connection of bytes within this computer, one end of which is given to somebody else, beside a question or an answer;
// and what somebody was given so, as one end of a relay.
export module luban.ipc.ends;

import std;
export import luban.ipc.client;
export import luban.ipc.relay;
import mcpplibs.os.ipc;

export namespace luban {

struct Ends {
    std::shared_ptr<mcpplibs::os::ipc::connection> mine;
    Handle                                         theirs;    // once it has been sent, its end there is the end of the connection
};
std::optional<Ends> ends();

// The one that came; nothing where it is none.
std::shared_ptr<mcpplibs::os::ipc::connection> given_end(Handles brought);

}  // namespace luban

module :private;

import openkal.conn;
import openkal.stream;
import openkal.types;

namespace luban {

using mcpplibs::os::ipc::connection;

std::optional<Ends> ends() {
    kal_conn mine {}, theirs {};
    if (kal_conn_pair(0, &mine, &theirs) != kal_ok) return std::nullopt;
    const kal_stream stream = kal_stream_of(kal_handle{kal::kind::conn, theirs.h});
    return Ends{std::make_shared<connection>(connection::adopt(mine.h)),
                Handle::part_of(Handle(static_cast<std::intptr_t>(theirs.h), kal::kind::conn), static_cast<std::intptr_t>(stream.h), kal::kind::stream)};
}

std::shared_ptr<connection> given_end(Handles brought) {
    kal_conn link {};
    if (brought.size() != 1 || kal_conn_adopt(kal_stream{static_cast<std::uintptr_t>(brought.front().release())}, 0, &link) != kal_ok) return nullptr;
    return std::make_shared<connection>(connection::adopt(link.h));
}

}  // namespace luban
