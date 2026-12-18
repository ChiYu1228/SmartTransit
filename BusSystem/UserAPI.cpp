#include "API.h"

using namespace std;

bool UserAPI::addUser(const string& username, const User& user) {
    if (username.empty() || !user.valid()) return false;
    if (!db.users.insert(username, user)) return false;
    db.autoSave();
    return true;
}

bool UserAPI::updateUser(const string& username, const User& user) {
    if (!user.valid() || !db.users.update(username, user)) return false;
    db.autoSave();
    return true;
}

bool UserAPI::deleteUser(const string& username) {
    if (!db.users.erase(username)) return false;
    db.autoSave();
    return true;
}

// 调用方传入密码摘要。用户名的哈希只用于定位桶，不能拿来计算密码摘要。
int UserAPI::login(const string& username, const string& passwordHash) const {
    const User* user = db.users.find(username);
    if (!user || user->passwordHash != passwordHash) return -1;
    return user->role;
}
