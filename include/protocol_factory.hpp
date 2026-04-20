#pragma once

#include <memory>

#include "protocol_client.hpp"

std::unique_ptr<IProtocolClient> createProtocolClient(ProtocolType protocol);
