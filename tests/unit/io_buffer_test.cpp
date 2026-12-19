#include <gtest/gtest.h>
#include <simple_http_client/io_buffer.h>

#include <cstring>
#include <memory>
#include <string>

namespace net {
namespace {

class ExternalBuffer : public IOBufferWithSize {
public:
    ExternalBuffer(char* data, int size) : IOBufferWithSize(data, size) {}
    ~ExternalBuffer() override { data_ = nullptr; }
};

TEST(IOBufferTest, SizedBufferWritesAndOwnsData) {
    auto buffer = std::make_unique<IOBuffer>(8);
    ASSERT_NE(nullptr, buffer->data());
    std::memcpy(buffer->data(), "payload", 8);
    EXPECT_STREQ("payload", buffer->data());
}

TEST(IOBufferTest, BufferWithSizeRemembersSize) {
    auto* raw = new IOBufferWithSize(16);
    std::unique_ptr<IOBuffer> buffer(raw);
    EXPECT_EQ(16, raw->size());
    ASSERT_NE(nullptr, raw->data());
}

TEST(IOBufferTest, ExternalDataConstructorDoesNotCopy) {
    char storage[] = "external";
    auto* raw = new ExternalBuffer(storage, 8);
    std::unique_ptr<IOBuffer> buffer(raw);
    EXPECT_EQ(storage, raw->data());
    EXPECT_EQ(8, raw->size());
}

TEST(IOBufferTest, StringBufferExposesStringBytes) {
    auto* raw = new StringIOBuffer("hello");
    std::unique_ptr<IOBuffer> buffer(raw);
    EXPECT_EQ(5u, raw->size());
    ASSERT_NE(nullptr, raw->data());
    EXPECT_EQ("hello", std::string(raw->data(), raw->size()));
}

TEST(IOBufferTest, DrainableBufferTracksConsumedAndRemainingBytes) {
    auto* base = new IOBufferWithSize(8);
    std::memcpy(base->data(), "abcdefgh", 8);
    auto* raw = new DrainableIOBuffer(base, 8);
    std::unique_ptr<IOBuffer> buffer(raw);

    EXPECT_EQ(8, raw->size());
    EXPECT_EQ(0, raw->BytesConsumed());
    EXPECT_EQ(8, raw->BytesRemaining());
    EXPECT_EQ("abcdefgh", std::string(raw->data(), raw->BytesRemaining()));

    raw->DidConsume(3);
    EXPECT_EQ(3, raw->BytesConsumed());
    EXPECT_EQ(5, raw->BytesRemaining());
    EXPECT_EQ("defgh", std::string(raw->data(), raw->BytesRemaining()));

    raw->SetOffset(6);
    EXPECT_EQ(6, raw->BytesConsumed());
    EXPECT_EQ(2, raw->BytesRemaining());
    EXPECT_EQ("gh", std::string(raw->data(), raw->BytesRemaining()));

    raw->DidConsume(2);
    EXPECT_EQ(8, raw->BytesConsumed());
    EXPECT_EQ(0, raw->BytesRemaining());
}

TEST(IOBufferTest, GrowableBufferGrowsMovesAndClampsOffset) {
    auto* raw = new GrowableIOBuffer();
    std::unique_ptr<IOBuffer> buffer(raw);
    EXPECT_EQ(0, raw->capacity());
    EXPECT_EQ(0, raw->offset());

    raw->SetCapacity(16);
    EXPECT_EQ(16, raw->capacity());
    ASSERT_NE(nullptr, raw->StartOfBuffer());
    EXPECT_EQ(16, raw->RemainingCapacity());

    raw->set_offset(8);
    EXPECT_EQ(8, raw->offset());
    EXPECT_EQ(8, raw->RemainingCapacity());
    EXPECT_EQ(raw->StartOfBuffer() + 8, raw->data());

    raw->SetCapacity(4);
    EXPECT_EQ(4, raw->capacity());
    EXPECT_EQ(4, raw->offset());
    EXPECT_EQ(0, raw->RemainingCapacity());
    EXPECT_EQ(raw->StartOfBuffer() + 4, raw->data());

    raw->SetCapacity(32);
    EXPECT_EQ(32, raw->capacity());
    EXPECT_EQ(4, raw->offset());
    EXPECT_EQ(28, raw->RemainingCapacity());
    EXPECT_EQ(raw->StartOfBuffer() + 4, raw->data());
}

TEST(IOBufferTest, WrappedBufferDoesNotOwnStackStorage) {
    char storage[] = "wrapped";
    auto* raw = new WrappedIOBuffer(storage);
    std::unique_ptr<IOBuffer> buffer(raw);
    EXPECT_EQ(storage, raw->data());
    EXPECT_STREQ("wrapped", raw->data());
}

}  // namespace
}  // namespace net
