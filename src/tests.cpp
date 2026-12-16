// Included by main.cpp. Run with START.cmd test. All fixtures stay outside live data.
struct TestClient
{
    App &app;
    string cookie;
    Json call(string op = "", Json body = Json::object(), bool ok = true)
    {
        httplib::Request req;
        httplib::Response res;
        req.path = "/api";
        req.method = op.empty() ? "GET" : "POST";
        req.set_header("Host", "127.0.0.1:8792");
        req.set_header("Origin", origin);
        req.set_header("X-Evora", "1");
        req.set_header("Cookie", cookie);
        body["op"] = op;
        req.body = body.dump();
        app.handle(req, res);
        if (res.has_header("Set-Cookie"))
            cookie = res.get_header_value("Set-Cookie");
        require((res.status != 400) == ok,
                "Unexpected result for " + op + ": " + res.body.substr(0, 150));
        return Json::parse(res.body);
    }
};
int runTests()
{
    fs::path home = fs::current_path();
    fs::path tmp = fs::temp_directory_path() / ("evora-test-" + token());
    fs::create_directory(tmp);
    fs::current_path(tmp);
    Reports list;
    list.insert({{"id", 1}});
    list.insert({{"id", 102}});
    list.erase(1);
    require(list.find(102) && !list.find(1));
    ClaimQueue q;
    q.enqueue(4);
    q.enqueue(6);
    require(q.dequeue() == 4 && q.dequeue() == 6);
    ReturnStack s;
    s.push(1);
    s.push(3);
    require(s.pop() == 3 && s.pop() == 1);
    MaxHeap heap;
    for (int i : {3, 7, 1, 4})
        heap.insert({{"score", i}, {"id", i}});
    require(heap.extract()["id"] == 7 && heap.extract()["id"] == 4);
    JsonList rows = {Json{{"id", 3}}, Json{{"id", 1}}, Json{{"id", 2}}};
    insertionSort(rows, false);
    require(rows[0]["id"] == 1);
    insertionSort(rows, true);
    require(rows[0]["id"] == 3);
    cout << "PASS linked list, collisions, FIFO, LIFO, max heap and insertion sort\n";
    App app;
    TestClient a{app}, b{app}, guest{app};
    require(guest.call()["items"].empty());
    guest.call("publish", Json::object(), false);
    Json account = {{"name", "Test A"},
                    {"sap", "100001"},
                    {"email", "a@example.invalid"},
                    {"password", "fixture-only"},
                    {"confirm", "fixture-only"}};
    a.call("register", account);
    b.call("register", account, false);
    account["name"] = "Test B";
    account["sap"] = "100002";
    account["email"] = "b@example.invalid";
    b.call("register", account);
    int uid = b.call()["user"]["id"];
    cout << "PASS separate student sessions, duplicate rejection and guest restrictions\n";
    string pic = "data:image/"
                 "png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+"
                 "A8AAQUBAScY42YAAAAASUVORK5CYII=";
    Json report = {{"type", "Lost"},
                   {"name", "Test sample"},
                   {"category", "Custom test"},
                   {"location", "Custom place"},
                   {"date", today()},
                   {"description", "Isolated fixture"},
                   {"images", Json::array()}};
    a.call("publish", report);
    int lost = a.call()["items"][0]["id"];
    report["type"] = "Found";
    b.call("publish", report, false);
    report["images"] = Json::array({pic, pic});
    b.call("publish", report);
    Json found = b.call()["items"][0];
    int id = found["id"];
    require(found["matches"][0]["score"] == 75 && found["images"].size() == 2);
    report["id"] = id;
    report["images"] = found["images"];
    report["name"] = "TEST SAMPLE";
    b.call("publish", report);
    a.call("publish", report, false);
    require(a.call()["notes"].size() == 1);
    cout << "PASS images, edit ownership, custom values, case-insensitive score and notifications\n";
    Json proof = {{"id", id}, {"lost", lost}, {"details", "Private proof"}, {"proof", pic}};
    b.call("claim", proof, false);
    a.call("claim", proof);
    a.call("claim", proof, false);
    Json c = b.call()["claims"][0];
    Json ref = {{"id", c["id"]}};
    require(guest.call()["claims"].empty() && !System(app.data).allowed(c["proof"]));
    require(System(app.data, uid).allowed(c["proof"]));
    a.call("approve", ref, false);
    b.call("reject", ref);
    a.call("claim", proof);
    ref["id"] = b.call()["claims"][1]["id"];
    a.call("message", {{"id", ref["id"]}, {"text", "Test chat"}, {"proof", pic}});
    require(b.call()["claims"][1]["messages"].size() == 1);
    b.call("approve", ref);
    b.call("confirm", ref);
    b.call("confirm", ref, false);
    require(a.call()["items"][0]["status"] == "Reserved");
    a.call("confirm", ref);
    require(a.call()["items"][1]["status"] == "Returned");
    a.call("message", ref, false);
    a.call("undo", ref, false);
    app.data = load();
    require(System(app.data, uid).latest() == ref["id"]);
    Json expired = app.data;
    expired["history"][0]["at"] = time(nullptr) - 86401;
    require(!System(expired, uid).latest());
    b.call("undo", ref);
    require(a.call()["claims"][1]["received"] == false);
    cout << "PASS private chat and proof, rejection, approval, double confirmation, restart, undo and "
            "expiry\n";
    b.call("delete", {{"id", id}});
    require(a.call()["claims"].empty() && a.call()["items"][0]["status"] == "Open");
    a.call("logout");
    require(a.call()["user"].is_null());
    a.call("login", {{"login", "100001"}, {"password", "fixture-only"}});
    require(a.call()["user"]["sap"] == "100001");
    TestClient extra{app};
    account.erase("sap");
    account["email"] = "third@example.invalid";
    extra.call("register", account);
    extra.call("register", account, false);
    account["email"] = "fourth@example.invalid";
    account["sap"] = "";
    extra.call("register", account);
    extra.call("logout");
    extra.call("login", {{"login", "THIRD@example.invalid"}, {"password", "fixture-only"}});
    require(extra.call()["user"]["email"] == "third@example.invalid");
    cout << "PASS multiple accounts without SAP, duplicate email rejection and email sign-in\n";
    ofstream("data/records.txt") << "bad file";
    bool rejected = false;
    try
    {
        load();
    }
    catch (...)
    {
        rejected = true;
    }
    require(rejected);
    fs::current_path(home);
    fs::remove_all(tmp);
    cout << "PASS active deletion, logout, SAP login, damaged data rejection\n";
    return 0;
}
