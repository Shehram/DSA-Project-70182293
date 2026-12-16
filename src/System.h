#pragma once
string clean(string s)
{
    size_t i = s.find_first_not_of(" \t\r\n");
    return i == string::npos ? "" : s.substr(i, s.find_last_not_of(" \t\r\n") - i + 1);
}
string lower(string s)
{
    for (char &c : s)
        c = char(tolower((unsigned char)c));
    return clean(s);
}
string field(const Json &p, string key, bool needed = true, int limit = 120)
{
    string value = clean(p.value(key, ""));
    require(!needed || !value.empty(), "Please enter " + key + ".");
    require(value.size() <= size_t(limit), key + " is too long.");
    return value;
}
string today()
{
    time_t now = time(nullptr);
    tm t{};
    localtime_s(&t, &now);
    char date[11];
    strftime(date, sizeof(date), "%Y-%m-%d", &t);
    return date;
}
bool sameField(const Json &a, const Json &b, string key)
{
    string value = lower(a.at(key));
    return !value.empty() && value == lower(b.at(key));
}
// Match score out of 100.
int score(const Json &a, const Json &b)
{
    if (a["owner"] == b["owner"] || a["type"] == b["type"] || a["status"] != "Open" ||
        b["status"] != "Open")
        return 0;
    if (!sameField(a, b, "name") && !sameField(a, b, "category"))
        return 0;
    return 30 * sameField(a, b, "name") + 25 * sameField(a, b, "category") +
           20 * sameField(a, b, "location") + 15 * sameField(a, b, "colour") +
           10 * sameField(a, b, "brand");
}
class System
{
  public:
    Json d;
    Reports reports;
    int me;
    explicit System(Json data, int user = 0) : d(move(data)), me(user)
    {
        Json &items = d["items"];
        // Head insertion reverses order, so read the saved list backwards.
        for (int i = int(items.size()) - 1; i >= 0; i--)
            reports.insert(items[i]);
    }
    int nextId()
    {
        int i = d["next"];
        d["next"] = i + 1;
        return i;
    }
    Json &item(int id)
    {
        Json *p = reports.find(id);
        require(p != nullptr, "Report no longer available.");
        return *p;
    }
    Json &find(string table, int id)
    {
        for (Json &row : d[table])
            if (row["id"] == id)
                return row;
        throw runtime_error("Record unavailable.");
    }
    void note(int user, string text, int report, int claim = 0)
    {
        d["notes"].push_back({{"id", nextId()},
                              {"user", user},
                              {"text", text},
                              {"report", report},
                              {"claim", claim},
                              {"at", time(nullptr)},
                              {"read", false}});
    }
    bool claimExists(int id)
    {
        for (Json &row : d["claims"])
            if (row["id"] == id)
                return true;
        return false;
    }
    int firstClaim(int report)
    {
        ClaimQueue q;
        // Claims enter the queue in evidence submission order, not chat creation order.
        JsonList entries;
        for (Json &c : d["claims"])
            if (c["report"] == report && c["status"] == "Pending")
                entries.push_back({{"id", c.value("queued", c["id"].get<int>())}, {"claim", c["id"]}});
        insertionSort(entries, false);
        for (Json &entry : entries)
            q.enqueue(entry["claim"]);
        return q.dequeue();
    }
    int latest()
    {
        ReturnStack stack;
        for (Json &h : d["history"])
            if (h["owner"] == me && time(nullptr) - h["at"].get<long long>() < 86400 &&
                !h["undone"].get<bool>() && reports.find(h["report"]))
                stack.push(h["claim"]);
        return stack.pop();
    }
    JsonList matches(Json &r)
    {
        MaxHeap heap;
        for (Node *n = reports.head; n; n = n->next)
        {
            int points = score(r, n->item);
            if (points)
                heap.insert({{"id", n->item["id"]}, {"score", points}});
        }
        JsonList result;
        while (!heap.a.empty())
            result.push_back(heap.extract());
        return result;
    }
    void login(string op, Json &p)
    {
        string pass = p.value("password", "");
        require(pass.size() >= 8 && pass.size() <= 128, "Password must be 8â€“128 characters.");
        if (op == "login")
        {
            string key = lower(field(p, "login"));
            for (Json &u : d["users"])
            {
                if (u["email"] != key && u["sap"] != key)
                    continue;
                if (digest(pass, u["salt"]) == u["hash"])
                {
                    me = u["id"];
                    return;
                }
            }
            throw runtime_error("Incorrect sign-in details.");
        }
        string sap = field(p, "sap", false), email = lower(field(p, "email"));
        require(sap.empty() || regex_match(sap, regex("[0-9]{5,15}")), "Enter a valid numeric SAP ID.");
        require(regex_match(email, regex("[^ @]+@[^ @]+\\.[^ @]+")), "Invalid email.");
        require(pass == p.value("confirm", ""), "Passwords do not match.");
        for (Json &u : d["users"])
            require((sap.empty() || u["sap"] != sap) && u["email"] != email,
                    "SAP ID or email already registered.");
        string salt = token();
        me = nextId();
        d["users"].push_back(
            {{"id", me},
             {"sap", sap},
             {"email", email},
             {"name", field(p, "name", false, 80).empty() ? "Student" : field(p, "name", false, 80)},
             {"salt", salt},
             {"hash", digest(pass, salt)}});
    }
    void publish(Json &p, int id)
    {
        Json r;
        if (id)
        {
            r = item(id);
            require(r["owner"] == me && r["status"] == "Open", "Only your open reports can be edited.");
            if (r["type"] != p["type"])
            {
                for (Json &c : d["claims"])
                {
                    if (c["report"] == id && (c["status"] == "Pending" || c["status"] == "Chat"))
                    {
                        require(p.value("closeChats", false),
                                "Confirm the change to close existing conversations.");
                        c["status"] = "Closed";
                        note(c["user"], "Report type changed. Conversation closed.", id, c["id"]);
                    }
                    if (c["lost"] == id)
                        c["lost"] = 0;
                }
            }
        }
        else
        {
            id = nextId();
            r = {{"id", id},
                 {"owner", me},
                 {"status", "Open"},
                 {"created", time(nullptr)},
                 {"images", Json::array()}};
        }
        for (string k : {"type", "name", "location", "category", "date"})
            r[k] = field(p, k);
        for (string k : {"colour", "brand", "exact", "time"})
            r[k] = field(p, k, false);
        r["description"] = field(p, "description", true, 2000);
        require(r["type"] == "Lost" || r["type"] == "Found");
        string date = r["date"];
        require(regex_match(date, regex("[0-9]{4}-[0-9]{2}-[0-9]{2}")) && date <= today(),
                "Check incident date.");
        tm t{};
        istringstream in(date);
        in >> get_time(&t, "%Y-%m-%d");
        int day = t.tm_mday;
        require(!in.fail() && mktime(&t) != -1 && day == t.tm_mday, "Invalid date.");
        Json &images = p["images"];
        require(images.is_array() && images.size() <= 5, "Maximum five images.");
        require(r["type"] == "Lost" || !images.empty(), "Found reports need at least one image.");
        Json files = Json::array();
        for (string img : images)
        {
            bool retained = false;
            for (Json &old : r["images"])
                if (old == img)
                    retained = true;
            files.push_back(retained ? img : imageFile(img));
        }
        r["images"] = files;
        if (reports.find(id))
            item(id) = r;
        else
            reports.insert(r);
        for (Json &m : matches(r))
        {
            if (m["score"] < 50)
                break;
            int other = m["id"];
            string text = "Possible match for #" + to_string(min(id, other)) + " and #" +
                          to_string(max(id, other));
            bool seen = false;
            for (Json &n : d["notes"])
                if (n["text"] == text)
                    seen = true;
            if (!seen)
            {
                note(me, text, other);
                note(item(other)["owner"], text, id);
            }
        }
    }
    void removeReport(int id, bool recovered)
    {
        Json &r = item(id);
        require(r["owner"] == me);
        if (recovered)
        {
            require(r["type"] == "Lost" && r["status"] == "Open");
            r["status"] = "Recovered";
            for (Json &c : d["claims"])
                if (c["report"] == id && (c["status"] == "Chat" || c["status"] == "Pending"))
                {
                    c["status"] = "Closed";
                    note(c["user"], "Item recovered", id, c["id"]);
                }
        }
        else
        {
            for (Json &c : d["claims"])
                if (c["report"] == id)
                {
                    note(c["user"], "Report removed by its author.", 0);
                }
            Json &claims = d["claims"];
            for (Json::iterator it = claims.begin(); it != claims.end();)
            {
                if ((*it)["report"] == id)
                    it = claims.erase(it);
                else
                {
                    if ((*it)["lost"] == id)
                        (*it)["lost"] = 0;
                    ++it;
                }
            }
            reports.erase(id);
        }
    }
    void profile(Json &p)
    {
        Json &u = find("users", me);
        u["name"] = field(p, "name", false, 80);
        if (u["name"] == "")
            u["name"] = "Student";
        string phone = field(p, "phone", false, 22);
        if (!phone.empty())
        {
            int digits = 0;
            for (char ch : phone)
                if (ch >= '0' && ch <= '9')
                    ++digits;
            require(digits >= 7 && digits <= 15 && regex_match(phone, regex("[+]?[0-9 ()-]+")),
                    "Enter a valid phone number.");
        }
        u["phone"] = phone;
        string term = field(p, "semester", false, 2);
        require(term.empty() || regex_match(term, regex("([1-9]|1[0-2])")), "Choose semester 1 to 12.");
        u["semester"] = term;
        string img = p.value("avatar", u.value("avatar", ""));
        if (img != u.value("avatar", ""))
            u["avatar"] = img.empty() ? "" : imageFile(img);
    }
    // Both entry points share one conversation for each student and report.
    void startConversation(Json &p, int id, bool directClaim)
    {
        Json &r = item(id);
        require(r["owner"] != me && r["status"] == "Open", "This report is not available for contact.");
        if (directClaim)
            require(r["type"] == "Found", "Claim unavailable.");
        for (Json &c : d["claims"])
        {
            if (c["report"] != id || c["user"] != me)
                continue;
            if (c["status"] == "Chat" && directClaim)
            {
                claimAction("evidence", p, c["id"]);
                return;
            }
            require(c["status"] != "Chat" && c["status"] != "Pending" && c["status"] != "Approved",
                    "Open the existing conversation in Chats.");
        }
        int cid = nextId();
        Json c = {{"id", cid},       {"user", me},        {"report", id},
                  {"lost", 0},       {"status", "Chat"},  {"details", ""},
                  {"mark", ""},      {"proof", ""},       {"messages", Json::array()},
                  {"handed", false}, {"received", false}, {"at", time(nullptr)}};
        string notice = "New ownership claim";
        if (directClaim)
            addEvidence(c, r, p);
        else
        {
            string text = field(p, "text", true, 2000);
            c["messages"].push_back(
                {{"sender", me}, {"text", text}, {"image", ""}, {"at", time(nullptr)}});
            notice = r["type"] == "Lost" ? "Someone may have found your item" : "New private message";
        }
        d["claims"].push_back(c);
        note(r["owner"], notice, id, cid);
    }
    void addEvidence(Json &c, const Json &report, const Json &p)
    {
        int linked = p.value("lost", 0);
        if (linked)
        {
            Json &lost = item(linked);
            require(report["type"] == "Found" && lost["owner"] == me && lost["type"] == "Lost" &&
                    lost["status"] == "Open");
        }
        c["lost"] = linked;
        c["details"] = field(p, "details", true, 2000);
        c["mark"] = field(p, "mark", false);
        string image = p.value("proof", "");
        c["proof"] = image.empty() ? "" : imageFile(image);
        c["status"] = "Pending";
    }
    // All return states apply to both reports when a lost report is linked.
    void setStatus(Json &report, int linked, const string &status)
    {
        report["status"] = status;
        if (linked)
            item(linked)["status"] = status;
    }
    void claimAction(string op, Json &p, int cid)
    {
        Json &c = find("claims", cid);
        int id = c["report"], user = c["user"], lost = c["lost"];
        Json &r = item(id);
        int owner = r["owner"];
        bool finder = me == (r["type"] == "Lost" ? user : owner);
        require(me == owner || me == user, "Private conversation.");
        int peer = me == owner ? user : owner;
        bool pending = c["status"] == "Pending", approved = c["status"] == "Approved";
        if (op == "evidence")
        {
            require(!finder && c["status"] == "Chat" && r["status"] == "Open",
                    "Cannot submit evidence.");
            addEvidence(c, r, p);
            c["queued"] = nextId();
            note(peer, "Ownership details submitted", id, cid);
        }
        else if (op == "message")
        {
            require(pending || approved || c["status"] == "Chat", "Chat closed.");
            string text = field(p, "text", false, 2000), img = p.value("proof", "");
            require(!text.empty() || !img.empty(), "Write a message or attach a photo.");
            c["messages"].push_back({{"sender", me},
                                     {"text", text},
                                     {"image", img.empty() ? "" : imageFile(img)},
                                     {"at", time(nullptr)}});
            note(peer, "New private message", id, cid);
        }
        else if (op == "approve" || op == "reject")
        {
            require(finder && pending && r["status"] == "Open" && firstClaim(id) == cid,
                    "Review the first pending claim.");
            if (op == "approve")
            {
                if (lost)
                    require(item(lost)["status"] == "Open", "Linked lost report is closed.");
                c["status"] = "Approved";
                setStatus(r, lost, "Reserved");
            }
            else
                c["status"] = "Rejected";
            note(peer, op == "approve" ? "Claim approved" : "Claim rejected", id, cid);
        }
        else if (op == "withdraw")
        {
            require(pending && !finder);
            c["status"] = "Withdrawn";
            note(peer, "Claim withdrawn", id, cid);
        }
        else if (op == "confirm")
        {
            string key = finder ? "handed" : "received";
            require(approved && c[key] == false, "Already confirmed or unavailable.");
            c[key] = true;
            note(peer, finder ? "Handover confirmed" : "Receipt confirmed", id, cid);
            if (c["handed"] == true && c["received"] == true)
            {
                Json closed = Json::array();
                for (Json &other : d["claims"])
                    if ((other["report"] == id || (lost && other["report"] == lost)) &&
                        (other["status"] == "Pending" || other["status"] == "Chat"))
                    {
                        other["prior"] = other["status"];
                        other["status"] = "Rejected";
                        closed.push_back(other["id"]);
                        note(other["user"], "Claim closed, item returned", id, other["id"]);
                    }
                d["history"].push_back({{"owner", r["type"] == "Lost" ? user : owner},
                                        {"report", id},
                                        {"claim", cid},
                                        {"closed", closed},
                                        {"at", time(nullptr)},
                                        {"undone", false}});
                c["status"] = "Completed";
                setStatus(r, lost, "Returned");
                for (int uid : {user, owner})
                    note(uid, "Return complete", id, cid);
            }
        }
        else if (op == "undo")
        {
            require(finder && c["status"] == "Completed" && latest() == cid,
                    "Only the latest return within 24 hours can be undone.");
            for (Json &h : d["history"])
                if (h["claim"] == cid && h["undone"] == false)
                {
                    h["undone"] = true;
                    for (int other : h["closed"])
                    {
                        if (!claimExists(other))
                            continue;
                        Json &row = find("claims", other);
                        row["status"] = row.value("prior", "Pending");
                        note(row["user"], "Claim reopened", id, other);
                    }
                }
            c["status"] = "Approved";
            c["handed"] = c["received"] = false;
            setStatus(r, lost, "Reserved");
            for (int uid : {user, owner})
                note(uid, "Return undone", id, cid);
        }
        else
            throw runtime_error("Unknown action.");
    }
    void change(string op, Json &p)
    {
        if (op == "login" || op == "register")
        {
            login(op, p);
            return;
        }
        require(me > 0, "Sign in first.");
        int id = p.value("id", 0);
        if (op == "publish")
            publish(p, id);
        else if (op == "delete" || op == "recover")
        {
            if (op == "delete")
                for (Json &c : d["claims"])
                    if (c["report"] == id && c["status"] == "Approved" && c["lost"] != 0)
                        item(c["lost"])["status"] = "Open";
            removeReport(id, op == "recover");
        }
        else if (op == "claim" || op == "contact")
            startConversation(p, id, op == "claim");
        else if (op == "profile")
            profile(p);
        else if (op == "seen")
        {
            Json &c = find("claims", id);
            require(c["user"] == me || item(c["report"])["owner"] == me);
            for (Json &n : d["notes"])
                if (n["user"] == me && n["claim"] == id)
                    n["read"] = true;
        }
        else if (op == "read")
        {
            for (Json &n : d["notes"])
                if (n["user"] == me && (!id || n["id"] == id))
                    n["read"] = true;
        }
        else
            claimAction(op, p, id);
    }
    Json view(bool newest)
    {
        JsonList items, claims, notes;
        Json user = nullptr;
        if (me)
        {
            user = find("users", me);
            user.erase("hash");
            user.erase("salt");
            for (Json &n : d["notes"])
                if (n["user"] == me)
                    notes.push_back(n);
            for (Json c : d["claims"])
            {
                Json &r = item(c["report"]);
                if (c["user"] != me && r["owner"] != me)
                    continue;
                c["peer"] = find("users", c["user"] == me ? r["owner"] : c["user"])["name"];
                c["first"] = firstClaim(c["report"]) == c["id"];
                claims.push_back(c);
            }
        }
        for (Node *n = reports.head; n; n = n->next)
        {
            Json r = n->item;
            if (r["owner"] == me)
                r["matches"] = matches(r);
            items.push_back(r);
        }
        insertionSort(items, newest);
        return {{"items", items}, {"user", user},     {"claims", claims},
                {"notes", notes}, {"undo", latest()}, {"today", today()}};
    }
    // Remove only obsolete files previously referenced by this database.
    vector<string> filenames()
    {
        vector<string> names;
        for (Json &u : d["users"])
            if (!u.value("avatar", "").empty())
                names.push_back(u["avatar"]);
        for (Node *n = reports.head; n; n = n->next)
            for (string img : n->item["images"])
                names.push_back(img);
        for (Json &c : d["claims"])
        {
            if (c["proof"] != "")
                names.push_back(c["proof"]);
            for (Json &m : c["messages"])
                if (m["image"] != "")
                    names.push_back(m["image"]);
        }
        return names;
    }
    bool allowed(string name)
    {
        if (me && find("users", me).value("avatar", "") == name)
            return true;
        for (Node *n = reports.head; n; n = n->next)
            for (Json &img : n->item["images"])
                if (img == name)
                    return true;
        if (me)
            for (Json &c : d["claims"])
            {
                if (c["user"] != me && item(c["report"])["owner"] != me)
                    continue;
                if (c["proof"] == name)
                    return true;
                for (Json &m : c["messages"])
                    if (m["image"] == name)
                        return true;
            }
        return false;
    }
};
