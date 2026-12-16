#pragma once
const string origin = "http://127.0.0.1:8792";
struct Session
{
    string key;
    int user;
    time_t end;
};
struct App
{
    Json data = load();
    vector<Session> sessions;
    mutex gate;
    void handle(const httplib::Request &req, httplib::Response &res)
    {
        lock_guard<mutex> lock(gate);
        res.set_header("Cache-Control", "no-store");
        res.set_header("X-Content-Type-Options", "nosniff");
        try
        {
            require(req.get_header_value("Host") == "127.0.0.1:8792", "Open " + origin);
            string cookie = req.get_header_value("Cookie");
            smatch match;
            regex pattern("EVORAdemoSid=([0-9a-f]{48})");
            string key = regex_search(cookie, match, pattern) ? match[1].str() : "";
            int user = 0;
            for (Session &s : sessions)
                if (s.key == key && s.end > time(nullptr))
                    user = s.user;
            System sys(data, user);
            if (req.path.find("/media/") == 0)
            {
                string name = req.path.substr(7);
                require(sys.allowed(name), "Image unavailable.");
                const char *type = name.find(".png") != string::npos   ? "image/png"
                                   : name.find(".jpg") != string::npos ? "image/jpeg"
                                                                       : "image/webp";
                res.set_content(fileBytes("uploads/" + name), type);
                return;
            }
            Json result;
            if (req.method == "GET")
            {
                result = sys.view(req.get_param_value("order") != "old");
                ifstream f("data/locations.txt");
                string line;
                result["locations"] = Json::array();
                while (getline(f, line))
                    if (!clean(line).empty())
                        result["locations"].push_back(clean(line));
            }
            else
            {
                require(req.get_header_value("Origin") == origin &&
                        req.get_header_value("X-Evora") == "1");
                Json p = Json::parse(req.body);
                string op = p.at("op");
                if (op != "logout")
                {
                    vector<string> before = sys.filenames();
                    sys.change(op, p);
                    sys.d["items"] = sys.reports.rows();
                    if (op != "login")
                    {
                        vector<string> after = sys.filenames();
                        save(sys.d);
                        data = move(sys.d);
                        for (const string &name : before)
                        {
                            if (find(after.begin(), after.end(), name) == after.end() &&
                                regex_match(name, regex(R"([a-f0-9]{48}\.(jpg|png|webp))")))
                            {
                                error_code ignored;
                                fs::remove(fs::path("uploads") / name, ignored);
                            }
                        }
                    }
                }
                if (op == "login" || op == "register" || op == "logout")
                {
                    for (Session &s : sessions)
                        if (s.key == key)
                            s.end = 0;
                    string sid;
                    if (op != "logout")
                    {
                        sid = token();
                        sessions.push_back({sid, sys.me, time(nullptr) + 28800});
                    }
                    res.set_header("Set-Cookie",
                                   "EVORAdemoSid=" + sid + "; HttpOnly; SameSite=Strict; Path=/");
                }
                result = {{"ok", true}};
            }
            res.set_content(result.dump(), "application/json");
        }
        catch (exception &e)
        {
            res.status = 400;
            res.set_content(Json{{"error", e.what()}}.dump(), "application/json");
        }
    }
};
void routes(httplib::Server &server, App &app)
{
    server.set_payload_max_length(36 * 1024 * 1024);
    server.set_mount_point("/", "web");
    // Send browser requests to the same handler.
    httplib::Server::Handler handler = [&app](const httplib::Request &req, httplib::Response &res) {
        app.handle(req, res);
    };
    server.Get("/api", handler);
    server.Post("/api", handler);
    server.Get(R"(/media/[a-f0-9]{48}\.(jpg|png|webp))", handler);
}
void serve()
{
    App app;
    httplib::Server server;
    routes(server, app);
    require(server.bind_to_port("127.0.0.1", 8792), "Cannot start on port 8792.");
    cout << "EVORA  " << origin << "   Keep open. Ctrl+C stops the server." << endl;
    if (!getenv("EVORA_TESTING"))
        ShellExecuteA(nullptr, "open", origin.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    server.listen_after_bind();
}
