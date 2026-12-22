// tests/test_message_frame.cpp
#include "test_framework.hpp"
#include <messageframe/MessageFrame.hpp>
#include <msgpack.hpp>
#include <vector>
#include <cstring>

using msgframe::MessageFrame;
using msgframe::ParameterValue;

// --------------------------------------------------------------------
// Group: Serialization — Checking binary packing and heap-reuse
// --------------------------------------------------------------------

TEST(Serialization, EndToEndPackUnpackWithHeavyAttachments) {
    MessageFrame source_frame;

	// Fill with metadata
	source_frame.add("system", "status", ParameterValue(std::string("operational")));
	source_frame.add("sensor", "reading", ParameterValue(3.14159));
	
	// Add a heavy raw binary attachment (e.g., an array of raw signals from an SDR)
	std::vector<uint8_t> mock_signal(2048, 0xAB);
	source_frame.add_attachment("raw_sdr_channel_A", std::move(mock_signal));
	
	// Serialize to a reusable buffer
	std::vector<uint8_t> buffer;
	source_frame.serialize(buffer);
	CHECK(buffer.size() > 0);
	
	// Deserialize to a completely new frame
	MessageFrame target_frame;
	bool unpack_ok = target_frame.deserialize(buffer.data(), buffer.size());
	CHECK(unpack_ok);
	
	// Check metadata consistency after network unpacking
    const auto* status = target_frame.find("system", "status");
    CHECK_NOT_NULL(status);
    if (status) {
        auto s = status->tryGetString();
        CHECK(s.has_value());
        if (s) CHECK_EQ(*s, std::string("operational"));
    }

    // Checking the preservation of binary attachments via vector indices
    const auto& target_attachments = target_frame.get_attachments();
    CHECK_EQ(target_attachments.size(), static_cast<size_t>(1));
    if (!target_attachments.empty()) {
        CHECK_EQ(target_attachments[0].name, std::string("raw_sdr_channel_A"));
        CHECK_EQ(target_attachments[0].raw_data.size(), static_cast<size_t>(2048));

        // Element-by-element inspection of buffer bytes
        CHECK_EQ(target_attachments[0].raw_data[0], static_cast<uint8_t>(0xAB));
        CHECK_EQ(target_attachments[0].raw_data[2047], static_cast<uint8_t>(0xAB));
    }
}

TEST(Serialization, CapacityRetentionOnConsecutiveSerializations) {
    MessageFrame msg;
    msg.add("dev", "p", ParameterValue(static_cast<int64_t>(42)));

    std::vector<uint8_t> shared_network_buffer;
    shared_network_buffer.reserve(4096); // Pool pre-allocation

    msg.serialize(shared_network_buffer);
    size_t cap_after_first = shared_network_buffer.capacity();

    // Check that VectorBuffer has not broken the capacity of our network pool
    CHECK(cap_after_first >= static_cast<size_t>(4096));

    // A second serialization to the same buffer should not provoke new allocations.
    msg.serialize(shared_network_buffer);
    CHECK_EQ(shared_network_buffer.capacity(), cap_after_first);
}

TEST(Serialization, StringParameterWithNonStringValueIsRejected) {
    // [String, 42]: the value must not end up as Type::String without a constructed std::string
    // inside, or its destructor destroys garbage.
    msgpack::zone zone;
    const std::vector<int> wire{ static_cast<int>(ParameterValue::Type::String), 42 };
    const msgpack::object obj(wire, zone);

    ParameterValue value(int64_t{ 7 });
    bool thrown = false;
    try {
        value.unpack(&obj);
    } catch (const std::exception&) {
        thrown = true;
    }
    CHECK(thrown);
    CHECK(value.getType() == ParameterValue::Type::Unknown);
}

TEST(Serialization, FalseElementCountsAndDeepNestingAreRejected) {
    MessageFrame msg;
    // [nil, map that claims 2^28 pairs
    const std::vector<uint8_t> big_map{ 0x93, 0xC0, 0xDF, 0x10, 0x00, 0x00, 0x00 };
    CHECK_FALSE(msg.deserialize(big_map.data(), big_map.size()));
    // [nil, {}, array that claims 2^28 elements
    const std::vector<uint8_t> big_array{ 0x93, 0xC0, 0x80, 0xDD, 0x10, 0x00, 0x00, 0x00 };
    CHECK_FALSE(msg.deserialize(big_array.data(), big_array.size()));

    // [nil, {}, [[[...]]]]: well-formed MessagePack, but no frame is nested that deep
    std::vector<uint8_t> deep{ 0x93, 0xC0, 0x80 };
    deep.insert(deep.end(), 1000, 0x91);
    deep.push_back(0xC0);
    CHECK_FALSE(msg.deserialize(deep.data(), deep.size()));
}

TEST(Serialization, SmallestElementsRoundTrip) {
    // Empty names and empty data are the smallest attachments, the tightest case for the limit
    // on element counts in deserialize().
    MessageFrame source;
    for (int i = 0; i < 5000; ++i) source.add_attachment("", {});
    std::vector<uint8_t> buffer;
    source.serialize(buffer);
    MessageFrame target;
    CHECK(target.deserialize(buffer.data(), buffer.size()));
    CHECK_EQ(target.get_attachments().size(), size_t{ 5000 });

    // The same for parameters: short keys and one-byte values
    MessageFrame params;
    for (char c = 'a'; c <= 'z'; ++c) params.add("", std::string(1, c), ParameterValue(true));
    params.serialize(buffer);
    CHECK(target.deserialize(buffer.data(), buffer.size()));
    CHECK_EQ(target.parameters_size(), size_t{ 26 });
}

TEST(Serialization, MalformedBinaryBufferReturnsFalseGracefully) {
    MessageFrame msg;
    // Feed the deserializer random binary garbage instead of MessagePack
    std::vector<uint8_t> garbage(50, 0xFE);

    bool result = msg.deserialize(garbage.data(), garbage.size());

    // The program should not crash on a Segmentation Fault; unpack should return false
    CHECK_FALSE(result);
}

int main() {
    return msgframe_test::run_all();
}
