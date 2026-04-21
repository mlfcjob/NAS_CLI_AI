#include "protocol_factory.hpp"

#include "curl_protocol_client.hpp"
#include "libnfs_protocol_client.hpp"
#include "libsmb2_protocol_client.hpp"
#include "local_mapped_client.hpp"

std::unique_ptr<IProtocolClient> createProtocolClient(ProtocolType protocol) {
    if (protocol == ProtocolType::SFTP || protocol == ProtocolType::WEBDAV) {
        return std::make_unique<CurlProtocolClient>(protocol);
    }
    if (protocol == ProtocolType::SMB) {
        return std::make_unique<Libsmb2ProtocolClient>();
    }
    if (protocol == ProtocolType::NFS) {
        return std::make_unique<LibnfsProtocolClient>();
    }
    return std::make_unique<LocalMappedProtocolClient>(protocol);
}
