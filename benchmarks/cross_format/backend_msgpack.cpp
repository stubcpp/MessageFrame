#include "bench.h"
#include <msgpack.hpp>
#include <map>
#include <string>

// msgpack-cxx has no in-memory document: packing reads directly from the
// prepared KV pool, unpacking materializes the wire bytes into a map.
// (Noted in methodology: the "add" phase here is trivial by design.)

class MsgPackBackend : public Backend {
public:
    const char* name() const override { return "msgpack-cxx"; }

    void reset() override {}

    void populate(size_t params_count, bool with_attachment, size_t attachment_bytes) override {
        if (m_pool.size() != params_count)
            m_pool = make_kvs(params_count);
        m_with_attachment = with_attachment;
        if (with_attachment && m_blob.size() != attachment_bytes)
            m_blob.assign(attachment_bytes, 0xAB);
    }

    void serialize(std::vector<uint8_t>& out) override {
        m_sbuf.clear();
        msgpack::packer<msgpack::sbuffer> pk(m_sbuf);
        pk.pack_map(m_with_attachment ? 2u : 1u);
        pk.pack(std::string("params"));
        pk.pack_map(static_cast<uint32_t>(m_pool.size()));
        for (const KV& kv : m_pool) {
            pk.pack(kv.key);
            switch (kv.type) {
                case KV::Type::Double: pk.pack(kv.d); break;
                case KV::Type::Int:    pk.pack(kv.i); break;
                case KV::Type::Bool:   pk.pack(kv.b); break;
                case KV::Type::Str:    pk.pack(kv.s); break;
            }
        }
        if (m_with_attachment) {
            pk.pack(std::string("attachment"));
            pk.pack_bin(m_blob.size());
            pk.pack_bin_body(reinterpret_cast<const char*>(m_blob.data()), m_blob.size());
        }
        out.assign(m_sbuf.data(), m_sbuf.data() + m_sbuf.size());
    }

    void deserialize(const uint8_t* data, size_t size) override {
        m_root.clear();
        msgpack::object_handle oh = msgpack::unpack(reinterpret_cast<const char*>(data), size);
        const msgpack::object obj = oh.get();
        const msgpack::object_kv* p = obj.via.map.ptr;
        for (uint32_t i = 0; i < obj.via.map.size; ++i) {
            std::string key = p[i].key.as<std::string>();
            m_root.emplace(std::move(key), p[i].val);
        }
    }

private:
    msgpack::sbuffer m_sbuf;
    std::vector<KV> m_pool;
    std::vector<uint8_t> m_blob;
    bool m_with_attachment = false;
    std::map<std::string, msgpack::object> m_root;
};

Backend* make_msgpack_backend() {
    return new MsgPackBackend();
}
