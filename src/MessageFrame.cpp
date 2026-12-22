#include "messageframe/MessageFrame.hpp"
#include "messageframe/Structures.hpp"
#include <msgpack.hpp>
#include <algorithm>
#include <cstring>


namespace msgframe {

    void MessageFrame::add_attachment(std::string name, std::vector<uint8_t> data) {
        attachments.push_back({ std::move(name), std::move(data) });
    }

    void MessageFrame::clear() noexcept {
        parameters.clear();
        attachments.clear();
    }

    // Serialization of the entire frame (Header + Parameters + Attachments)
    void MessageFrame::serialize(std::vector<uint8_t>& output_buffer) const {
        output_buffer.clear();
        if (output_buffer.capacity() < 512) {
            output_buffer.reserve(512); // Prevents the first 4-5 heap reallocations
        }
        VectorBuffer vbuf(output_buffer);
        msgpack::packer<VectorBuffer> pk(&vbuf);

        // Top-level structure: Fixed array of 3 elements [Header, Parameters, Attachments]
        pk.pack_array(3);

        // 1. Pack the header
        m_header.pack(&pk);

        // 2. Pack the parameter map
        parameters.pack(&pk);

        // 3. Pack binary attachments
        pk.pack_array(attachments.size());
        for (const auto& attach : attachments) {
            pk.pack_array(2); // Pair: [Name, Data]
            pk.pack(attach.name);

            // Write large byte array in MessagePack BIN format
            pk.pack_bin(attach.raw_data.size());
            pk.pack_bin_body(reinterpret_cast<const char*>(attach.raw_data.data()), attach.raw_data.size());
        }
    }

    // Deserialization of the entire frame from a raw network buffer
    bool MessageFrame::deserialize(const uint8_t* data, size_t size) {
        if (!data || size == 0) return false;

        try {
            // Parse the MessagePack object tree "on the fly"
            // A parameter or an attachment takes at least 4 bytes, so a larger element count is false.
            // msgpack would allocate memory for the declared count before reading the elements.
            const size_t max_count = size / 4 + 8; // + 8: the header fields
            const size_t max_depth = 8;            // a frame needs 3 levels
            const msgpack::unpack_limit limits(max_count, max_count, size, size, size, max_depth);
            msgpack::object_handle oh = msgpack::unpack(reinterpret_cast<const char*>(data), size, nullptr, nullptr, limits);
            msgpack::object const& root_obj = oh.get();

            // Root element must be an array of 3 elements
            if (root_obj.type != msgpack::type::ARRAY || root_obj.via.array.size < 3) {
                return false;
            }

            const auto* root_ptr = root_obj.via.array.ptr;

            // 1. Deserialize header
            m_header.unpack(&root_ptr[0]);

            // 2. Deserialize parameters
            parameters.unpack(&root_ptr[1]);

            // 3. Deserialize attachments
            attachments.clear();

            const auto& attach_arr_obj = root_ptr[2];
            if (attach_arr_obj.type == msgpack::type::ARRAY) {
                size_t attach_count = attach_arr_obj.via.array.size;
                attachments.reserve(attach_count);
                const auto* attach_ptr = attach_arr_obj.via.array.ptr;

                for (size_t i = 0; i < attach_count; ++i) {
                    if (attach_ptr[i].type == msgpack::type::ARRAY && attach_ptr[i].via.array.size >= 2) {
                        const auto* pair_ptr = attach_ptr[i].via.array.ptr;
                        attachments.emplace_back(Attachment{
                            pair_ptr[0].as<std::string>(),
                            std::vector<uint8_t>()
                        });
                        auto& raw_data = attachments.back().raw_data;
                        if (pair_ptr[1].type == msgpack::type::BIN) {
                            size_t bin_size = pair_ptr[1].via.bin.size;
                            raw_data.resize(bin_size);
                            if (bin_size > 0) {
                                std::memcpy(raw_data.data(), pair_ptr[1].via.bin.ptr, bin_size);
                            }
                        }
                    }
                }
            }

            return true;
        }
        catch (const std::exception&) {
            // Protection against crashes in case of corrupted binary packet
            return false;
        }
    }
} // namespace msgframe
