#include "connection_manager.hpp"

bool ConnectionManager::connect(const ConnectionProfile& profile, std::string& error) {
    auto next_client = createProtocolClient(profile.protocol);
    if (!next_client->connect(profile, error)) {
        return false;
    }
    client_ = std::move(next_client);
    return true;
}

std::vector<FileEntry> ConnectionManager::listDirectory(const std::string& path, std::string& error) {
    if (!client_) {
        error = "No active connection";
        return {};
    }
    return client_->listDirectory(path, error);
}

bool ConnectionManager::uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error) {
    if (!client_) {
        error = "No active connection";
        return false;
    }
    return client_->uploadFile(local_path, remote_path, error);
}

bool ConnectionManager::downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error) {
    if (!client_) {
        error = "No active connection";
        return false;
    }
    return client_->downloadFile(remote_path, local_path, error);
}

bool ConnectionManager::createDirectory(const std::string& remote_path, std::string& error) {
    if (!client_) {
        error = "No active connection";
        return false;
    }
    return client_->createDirectory(remote_path, error);
}

bool ConnectionManager::renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error) {
    if (!client_) {
        error = "No active connection";
        return false;
    }
    return client_->renamePath(old_remote_path, new_remote_path, error);
}

bool ConnectionManager::copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    if (!client_) {
        error = "No active connection";
        return false;
    }
    return client_->copyPath(source_remote_path, target_remote_path, error);
}

bool ConnectionManager::movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    if (!client_) {
        error = "No active connection";
        return false;
    }
    return client_->movePath(source_remote_path, target_remote_path, error);
}

bool ConnectionManager::removePath(const std::string& remote_path, std::string& error) {
    if (!client_) {
        error = "No active connection";
        return false;
    }
    return client_->removePath(remote_path, error);
}
