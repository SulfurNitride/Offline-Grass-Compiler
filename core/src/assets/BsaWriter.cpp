#include "ogc/assets/BsaWriter.h"

#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <fstream>
#include <map>
#include <stdexcept>
#include <thread>

namespace ogc
{
    namespace
    {
        namespace fs = std::filesystem;

        struct File
        {
            fs::path path;
            std::string folder, name;  // lower case, backslashes
            std::uint64_t folderHash{}, hash{};
            std::uint32_t stored{}, offset{};
        };

        std::string Lower(std::string text)
        {
            for (auto& c : text) {
                if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
                if (c == '/') c = '\\';
            }
            return text;
        }

        std::string Read(const fs::path& path)
        {
            std::ifstream in(path, std::ios::binary | std::ios::ate);
            std::string data(in ? std::size_t(in.tellg()) : 0, '\0');
            in.seekg(0);
            if (!in.read(data.data(), std::streamsize(data.size()))) throw std::runtime_error("cannot read " + path.string());
            return data;
        }

        void Add(std::string& to, std::uint64_t value, int bytes = 4)
        {
            for (int i = 0; i < bytes; ++i) to += char(value >> (8 * i) & 255);
        }

        // As the games store it: its size, then a zlib stream.
        std::string Compressed(const std::string& data)
        {
            std::string out;
            Add(out, data.size());
            auto size = compressBound(uLong(data.size()));
            out.resize(4 + size);
            if (compress2(reinterpret_cast<Bytef*>(out.data() + 4), &size, reinterpret_cast<const Bytef*>(data.data()),
                    uLong(data.size()), 6) != Z_OK) {
                throw std::runtime_error("cannot compress");
            }
            out.resize(4 + size);
            return out;
        }

        void Write(const fs::path& path, std::vector<File>& files, std::size_t& next, std::uint32_t version,
            std::uint32_t kind, unsigned threads, std::uint64_t most)
        {
            // Textures have their path before them, as in the games' own archives. New Vegas
            // knows a loaded texture by it: without, each model loads the same one again.
            const bool named = kind == 2;
            // How many fit is known only once they are compressed, and the names come
            // before them: they go to a file of their own first.
            const auto part = fs::path(path).concat(".part");
            const auto first = next;
            std::uint64_t size = 0;
            {
                std::ofstream data(part, std::ios::binary);
                const std::size_t batch = std::size_t(threads) * 4;
                bool full = false;
                while (next < files.size() && !full) {
                    const auto count = std::min(batch, files.size() - next);
                    std::vector<std::string> packed(count), errors(count);
                    std::atomic<std::size_t> turn = 0;
                    const auto work = [&] {
                        for (std::size_t i; (i = turn++) < count;) {
                            try {
                                const auto& file = files[next + i];
                                if (named) {
                                    const auto name = file.folder + "\\" + file.name;
                                    if (name.size() > 255) throw std::runtime_error("path too long for an archive: " + name);
                                    packed[i] = char(name.size()) + name;
                                }
                                packed[i] += Compressed(Read(file.path));
                            } catch (const std::exception& error) {
                                errors[i] = error.what();
                            }
                        }
                    };
                    std::vector<std::thread> workers;
                    for (std::size_t i = 1; i < std::min<std::size_t>(threads, count); ++i) workers.emplace_back(work);
                    work();
                    for (auto& worker : workers) worker.join();
                    for (std::size_t i = 0; i < count; ++i) {
                        if (!errors[i].empty()) throw std::runtime_error(errors[i]);
                        if (next > first && size + packed[i].size() > most) {
                            full = true;
                            break;
                        }
                        files[next].stored = std::uint32_t(packed[i].size());
                        files[next].offset = std::uint32_t(size);  // of the data, for now
                        size += packed[i].size();
                        data.write(packed[i].data(), std::streamsize(packed[i].size()));
                        ++next;
                    }
                }
                if (!data.flush()) throw std::runtime_error("cannot write " + part.string());
            }
            std::vector<std::vector<const File*>> folders;
            for (auto i = first; i < next; ++i) {
                if (folders.empty() || folders.back().front()->folder != files[i].folder) folders.emplace_back();
                folders.back().push_back(&files[i]);
            }
            std::uint64_t folderNames = 0, fileNames = 0;
            for (const auto& folder : folders) folderNames += folder.front()->folder.size() + 1;
            for (auto i = first; i < next; ++i) fileNames += files[i].name.size() + 1;
            const auto start = 36 + folders.size() * 16 + folders.size() + folderNames + (next - first) * 16 + fileNames;

            std::string head("BSA\0", 4);
            Add(head, version);
            Add(head, 36);
            Add(head, named ? 0x187 : 0x87);  // names of folders and files, compressed, as the games' own
            Add(head, folders.size());
            Add(head, next - first);
            Add(head, folderNames);
            Add(head, fileNames);
            Add(head, kind);
            std::uint64_t at = 36 + folders.size() * 16 + fileNames;
            for (const auto& folder : folders) {
                Add(head, folder.front()->folderHash, 8);
                Add(head, folder.size());
                Add(head, at);
                at += 1 + folder.front()->folder.size() + 1 + folder.size() * 16;
            }
            for (const auto& folder : folders) {
                Add(head, folder.front()->folder.size() + 1, 1);
                head += folder.front()->folder + '\0';
                for (const auto* file : folder) {
                    Add(head, file->hash, 8);
                    Add(head, file->stored);
                    Add(head, start + file->offset);
                }
            }
            for (auto i = first; i < next; ++i) head += files[i].name + '\0';

            std::ofstream out(path, std::ios::binary);
            out.write(head.data(), std::streamsize(head.size()));
            {
                std::ifstream data(part, std::ios::binary);
                out << data.rdbuf();
            }
            if (head.size() != start || !out.flush()) throw std::runtime_error("cannot write " + path.string());
            out.close();
            if (fs::file_size(path) != start + size) throw std::runtime_error("cannot write " + path.string());
            fs::remove(part);
            for (auto i = first; i < next; ++i) fs::remove(files[i].path);
        }
    }

    std::uint64_t BsaHash(std::string_view stem, std::string_view extension)
    {
        const auto mix = [](std::string_view text) {
            std::uint32_t hash = 0;
            for (const char c : text) hash = hash * 0x1003Fu + std::uint8_t(c);
            return hash;
        };
        const auto at = [&](std::size_t i) { return std::uint32_t(std::uint8_t(stem[i])); };
        const auto size = stem.size();
        std::uint32_t low = size == 0 ? 0 : at(size - 1) | (size > 2 ? at(size - 2) << 8 : 0) | std::uint32_t(size) << 16 | at(0) << 24;
        if (extension == ".kf") low |= 0x80;
        if (extension == ".nif") low |= 0x8000;
        if (extension == ".dds") low |= 0x8080;
        if (extension == ".wav") low |= 0x80000000;
        const std::uint32_t high = (size > 3 ? mix(stem.substr(1, size - 3)) : 0) + mix(extension);
        return std::uint64_t(high) << 32 | low;
    }

    std::vector<fs::path> PackBsa(const fs::path& folder, const fs::path& name, std::uint32_t version, unsigned threads,
        const std::function<bool(const std::string&)>& keep, std::uint64_t most)
    {
        std::vector<fs::path> archives;
        for (const auto& [kind, label] : { std::pair{ "meshes", " - Meshes" }, std::pair{ "textures", " - Textures" } }) {
            std::vector<File> files;
            for (const auto& entry : fs::recursive_directory_iterator(folder)) {
                if (!entry.is_regular_file()) continue;
                File file;
                file.path = entry.path();
                const auto relative = file.path.lexically_relative(folder);
                file.folder = Lower(relative.parent_path().generic_string());
                file.name = Lower(relative.filename().generic_string());
                if (file.folder != kind && !file.folder.starts_with(std::string(kind) + "\\")) continue;
                if (keep && keep(file.folder + "\\" + file.name)) continue;
                const auto dot = std::min(file.name.rfind('.'), file.name.size());
                file.folderHash = BsaHash(file.folder);
                file.hash = BsaHash(std::string_view(file.name).substr(0, dot), std::string_view(file.name).substr(dot));
                files.push_back(std::move(file));
            }
            std::sort(files.begin(), files.end(), [](const File& a, const File& b) {
                return a.folderHash != b.folderHash ? a.folderHash < b.folderHash : a.hash < b.hash;
            });
            for (std::size_t i = 1; i < files.size(); ++i) {
                if (files[i].folderHash == files[i - 1].folderHash && files[i].hash == files[i - 1].hash) {
                    throw std::runtime_error("two files with the same number: " + files[i - 1].path.string() + ", " + files[i].path.string());
                }
            }
            for (std::size_t next = 0, count = 1; next < files.size(); ++count) {
                archives.push_back(fs::path(name).concat(label + (count > 1 ? " " + std::to_string(count) : std::string()) + ".bsa"));
                Write(archives.back(), files, next, version, std::string(kind) == "meshes" ? 1 : 2, std::max(threads, 1u), most);
            }
        }
        std::vector<fs::path> folders;
        for (const auto& entry : fs::recursive_directory_iterator(folder)) {
            if (entry.is_directory()) folders.push_back(entry.path());
        }
        std::sort(folders.rbegin(), folders.rend());  // what is inside first
        for (const auto& path : folders) {
            if (fs::is_empty(path)) fs::remove(path);
        }
        return archives;
    }
}
