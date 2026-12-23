// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Network/MessageUtils.h>
#include <Urho3D/Network/NetworkConnection.h>

namespace
{

class ClosedConnection : public NetworkConnection
{
public:
    using NetworkConnection::NetworkConnection;
    bool Connect(const URL& url) override { return false; }
    unsigned GetMaxMessageSize() const override { return 0; }
};

} // namespace

TEST_CASE("LargeMessageWriter drops the message of a closed connection")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto connection = MakeShared<ClosedConnection>(context);

    VectorBuffer buffer;
    ea::string debugInfo;
    {
        LargeMessageWriter writer{*connection, buffer, debugInfo, MSG_USER, MSG_USER};
        writer.GetBuffer().WriteInt(1);
    }

    CHECK(buffer.GetSize() == 0);
}
