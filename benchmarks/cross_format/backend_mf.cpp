#include "bench.h"
#include <messageframe/MessageFrame.hpp>
#include <memory>

class MFBackend : public Backend {
public:
    explicit MFBackend(size_t reserve_hint = 0) {
        msgframe::FrameConfig cfg;
        cfg.initial_reserve = reserve_hint;
        m_msg.reset(new msgframe::MessageFrame(200, 7, 1, 2, 0, 1, 0, cfg));
        m_recv.reset(new msgframe::MessageFrame());
        m_reserve_hint = reserve_hint;
    }

    const char* name() const override {
        return m_reserve_hint ? "MessageFrame+reserve" : "MessageFrame";
    }

    void reset() override { m_msg->clear(); }

    void populate(size_t params_count, bool with_attachment, size_t attachment_bytes) override {
        if (m_pool.size() != params_count)
            m_pool = make_kvs(params_count);
        for (const KV& kv : m_pool) {
            switch (kv.type) {
                case KV::Type::Double: m_msg->add(kv.device, kv.param, msgframe::VALUE(kv.d)); break;
                case KV::Type::Int:    m_msg->add(kv.device, kv.param, msgframe::VALUE(kv.i)); break;
                case KV::Type::Bool:   m_msg->add(kv.device, kv.param, msgframe::VALUE(kv.b)); break;
                case KV::Type::Str:    m_msg->add(kv.device, kv.param, msgframe::VALUE(kv.s.c_str())); break;
            }
        }
        if (with_attachment) {
            std::vector<uint8_t> blob(attachment_bytes, 0xAB);
            m_msg->add_attachment("raw_iq", std::move(blob));
        }
    }

    void serialize(std::vector<uint8_t>& out) override { m_msg->serialize(out); }

    void deserialize(const uint8_t* data, size_t size) override {
        m_recv->deserialize(data, size);
    }

private:
    size_t m_reserve_hint = 0;
    std::unique_ptr<msgframe::MessageFrame> m_msg;
    std::unique_ptr<msgframe::MessageFrame> m_recv;
    std::vector<KV> m_pool;
};

Backend* make_mf_backend(size_t reserve_hint) {
    return new MFBackend(reserve_hint);
}
