#pragma once
#include <filesystem>
#include <fstream>
#include <bcrypt.h>
#include <wincrypt.h>
#pragma comment(lib, "crypt32.lib")
namespace fs = std::filesystem;
void require(bool ok, string reason = "Invalid request.")
{
    if (!ok)
        throw runtime_error(reason);
}
string token()
{
    unsigned char bytes[24];
    require(BCryptGenRandom(nullptr, bytes, 24, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0);
    string out;
    for (unsigned char b : bytes)
    {
        const char *digits = "0123456789abcdef";
        out += digits[b / 16];
        out += digits[b % 16];
    }
    return out;
}
string digest(string password, string salt)
{
    BCRYPT_ALG_HANDLE alg;
    require(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr,
                                        BCRYPT_ALG_HANDLE_HMAC_FLAG) == 0);
    unsigned char key[32];
    NTSTATUS status = BCryptDeriveKeyPBKDF2(alg, (PUCHAR)password.data(), ULONG(password.size()),
                                            (PUCHAR)salt.data(), ULONG(salt.size()), 600000, key, 32, 0);
    BCryptCloseAlgorithmProvider(alg, 0);
    require(status == 0);
    return Json::binary(vector<uint8_t>(key, key + 32)).dump();
}
void save(const Json &d);
Json load()
{
    fs::create_directories("data");
    fs::create_directories("uploads");
    if (!fs::exists("data/records.txt"))
    {
        Json first = Json::parse(R"({"next":1,"users":[],"items":[],"claims":[],"notes":[],"history":[]})");
        if (!fs::exists("examples/reports.json"))
            return first;

        // Only a new local installation receives these classroom examples.
        ifstream examples("examples/reports.json");
        first["items"] = Json::parse(examples);
        for (const Json &report : first["items"])
        {
            int id = report.at("id");
            if (id >= first["next"])
                first["next"] = id + 1;
            for (string name : report.at("images"))
            {
                require(regex_match(name, regex("[a-f0-9]{48}[.]jpg")), "Invalid example filename.");
                fs::copy_file(fs::path("examples") / name, fs::path("uploads") / name,
                              fs::copy_options::skip_existing);
            }
        }
        for (string role : {"owner", "finder"})
        {
            string salt = token();
            first["users"].push_back({{"id", role == "owner" ? 1 : 2}, {"name", "Demo " + role},
                                      {"email", role + "@example.invalid"}, {"sap", ""},
                                      {"salt", salt}, {"hash", digest("ClassDemo26", salt)}});
        }
        save(first);
        return first;
    }
    ifstream file("data/records.txt");
    Json d = Json::parse(file);
    for (string k : {"users", "items", "claims", "notes", "history"})
        require(d.at(k).is_array());
    require(d.at("next").is_number_integer());
    return d;
}
void save(const Json &d)
{
    ofstream file("data/temp.txt", ios::binary);
    file << d.dump(2);
    file.close();
    require(bool(file) && MoveFileExA("data/temp.txt", "data/records.txt",
                                      MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH),
            "Save failed. Check disk space and permissions.");
}
string fileBytes(string path)
{
    ifstream in(path, ios::binary);
    require(bool(in), "File unavailable.");
    return string(istreambuf_iterator<char>(in), {});
}
// Accept only images and generate server-owned filenames.
string imageFile(const string &url)
{
    size_t comma = url.find(',');
    require(comma < 30 && url.size() < 7100000, "Use an image under 5 MB.");
    string raw(url.size(), 0);
    DWORD size = DWORD(raw.size());
    require(CryptStringToBinaryA(url.c_str() + comma + 1, 0, CRYPT_STRING_BASE64, (BYTE *)raw.data(),
                                 &size, nullptr, nullptr),
            "Invalid image.");
    require(size > 12 && size <= 5242880, "Invalid image size.");
    raw.resize(size);
    string ext;
    if (raw.compare(0, 3, "\xff\xd8\xff") == 0)
        ext = ".jpg";
    if (raw.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0)
        ext = ".png";
    if (raw.substr(0, 4) == "RIFF" && raw.substr(8, 4) == "WEBP")
        ext = ".webp";
    require(!ext.empty(), "Select JPG, PNG or WebP.");
    string name = token() + ext;
    ofstream file("uploads/" + name, ios::binary);
    file.write(raw.data(), size);
    file.close();
    require(bool(file), "Image could not be saved.");
    return name;
}
