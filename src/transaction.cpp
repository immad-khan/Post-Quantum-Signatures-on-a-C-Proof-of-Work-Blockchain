#include "pqc/transaction.hpp"

#include "pqc/crypto/sha256.hpp"
#include "pqc/serialization.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
namespace pqc {
namespace {

constexpr std::size_t kMinimumInputSize = 44;
constexpr std::size_t kMinimumOutputSize = 40;

std::uint32_t checked_u32(std::size_t value, const char* field) {
    if (value > std::numeric_limits<std::uint32_t>::max()) {
        throw std::length_error(
            std::string(field) + " exceeds the uint32 encoding limit");
    }

    return static_cast<std::uint32_t>(value);
}

void write_outpoint(ByteWriter& writer, const OutPoint& outpoint) {
    writer.write_bytes(outpoint.transaction_id);
    writer.write_u32_le(outpoint.output_index);
}

void write_input(
    ByteWriter& writer,
    const TransactionInput& input,
    bool include_signature) {

    write_outpoint(writer, input.previous_output);

    writer.write_u32_le(
        checked_u32(input.public_key.size(), "Public-key length"));
    writer.write_bytes(input.public_key);

    if (include_signature) {
        writer.write_u32_le(
            checked_u32(input.signature.size(), "Signature length"));
        writer.write_bytes(input.signature);
    }
}

void write_output(
    ByteWriter& writer,
    const TransactionOutput& output) {

    writer.write_u64_le(output.value);
    writer.write_bytes(output.address);
}

Bytes serialize_transaction(
    const Transaction& transaction,
    bool include_signatures) {

    ByteWriter writer;

    writer.write_u32_le(transaction.version);
    writer.write_u8(static_cast<Byte>(transaction.scheme_id));

    writer.write_u32_le(
        checked_u32(transaction.inputs.size(), "Input count"));

    for (const auto& input : transaction.inputs) {
        write_input(writer, input, include_signatures);
    }

    writer.write_u32_le(
        checked_u32(transaction.outputs.size(), "Output count"));

    for (const auto& output : transaction.outputs) {
        write_output(writer, output);
    }

    writer.write_u32_le(transaction.lock_time);

    return writer.bytes();
}

Bytes read_byte_vector(ByteReader& reader) {
    const auto length = reader.read_u32_le();
    const auto bytes = reader.read_bytes(length);

    return Bytes(bytes.begin(), bytes.end());
}

void require_plausible_count(
    std::uint32_t count,
    std::size_t minimum_item_size,
    std::size_t remaining,
    const char* field) {

    if (count > remaining / minimum_item_size) {
        throw std::out_of_range(
            std::string(field) +
            " is impossible for the remaining input size");
    }
}

} // namespace

Bytes Transaction::serialize() const {
    return serialize_transaction(*this, true);
}

Bytes Transaction::serialize_for_txid() const {
    return serialize_transaction(*this, false);
}

Transaction Transaction::decode(ByteReader& reader) {
    Transaction transaction;

    transaction.version = reader.read_u32_le();
    transaction.scheme_id =
        static_cast<SchemeId>(reader.read_u8());

    const auto input_count = reader.read_u32_le();

    require_plausible_count(
        input_count,
        kMinimumInputSize,
        reader.remaining(),
        "Input count");

    transaction.inputs.reserve(input_count);

    for (std::uint32_t i = 0; i < input_count; ++i) {
        TransactionInput decoded_input;

        const auto previous_id =
            reader.read_bytes(
                decoded_input.previous_output.transaction_id.size());

        std::copy(
            previous_id.begin(),
            previous_id.end(),
            decoded_input.previous_output.transaction_id.begin());

        decoded_input.previous_output.output_index =
            reader.read_u32_le();

        decoded_input.public_key = read_byte_vector(reader);
        decoded_input.signature = read_byte_vector(reader);

        transaction.inputs.push_back(std::move(decoded_input));
    }

    const auto output_count = reader.read_u32_le();

    require_plausible_count(
        output_count,
        kMinimumOutputSize,
        reader.remaining(),
        "Output count");

    transaction.outputs.reserve(output_count);

    for (std::uint32_t i = 0; i < output_count; ++i) {
        TransactionOutput output;

        output.value = reader.read_u64_le();

        const auto address = reader.read_bytes(output.address.size());

        std::copy(
            address.begin(),
            address.end(),
            output.address.begin());

        transaction.outputs.push_back(output);
    }

    transaction.lock_time = reader.read_u32_le();

    return transaction;
}

Transaction Transaction::deserialize(std::span<const Byte> input) {
    ByteReader reader{input};

    auto transaction = decode(reader);
    reader.require_empty();

    return transaction;
}

Hash256 Transaction::id() const {
    const Bytes encoded = serialize_for_txid();
    return sha256d(encoded);
}

} // namespace pqc
