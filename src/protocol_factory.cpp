#include "protocol_factory.hpp"

#include "local_mapped_client.hpp"

std::unique_ptr<IProtocolClient> createProtocolClient(ProtocolType protocol) {
    return std::make_unique<LocalMappedProtocolClient>(protocol);
}
