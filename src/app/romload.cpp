// romload.cpp
#include "romload.h"
#include "miniz.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>

#if defined(_WIN32)
#include <winapifamily.h>
#if defined(WINAPI_FAMILY) && WINAPI_FAMILY == WINAPI_FAMILY_APP
#define NOMINMAX
#include <windows.h>
// UWP / Xbox: folders outside the app's own (D:\DevelopmentFiles...) are only reachable with
// the broadFileSystemAccess capability and the *FromApp file functions
#define NBAJAM_FROMAPP 1
#include <fcntl.h>
#include <fileapifromapp.h>
#include <io.h>
#endif
#endif

namespace fs = std::filesystem;

static std::string u8s(const fs::path &p)
{
	auto u = p.u8string();
	return std::string(u.begin(), u.end());
}

static fs::path P(const std::string &s)
{
	return fs::path(std::u8string(s.begin(), s.end()));
}

#ifdef NBAJAM_FROMAPP
static std::wstring W(const std::string &s) { return P(s).wstring(); }
#endif

static FILE *fopen_u8(const std::string &path, const char *mode)
{
#ifdef NBAJAM_FROMAPP
	bool wr = std::strchr(mode, 'w') != nullptr;
	HANDLE h = CreateFile2FromAppW(W(path).c_str(), wr ? GENERIC_WRITE : GENERIC_READ, wr ? 0 : FILE_SHARE_READ,
	                               wr ? CREATE_ALWAYS : OPEN_EXISTING, nullptr);
	if (h == INVALID_HANDLE_VALUE) return nullptr;
	int fd = _open_osfhandle(intptr_t(h), (wr ? 0 : _O_RDONLY) | _O_BINARY);
	if (fd < 0) { CloseHandle(h); return nullptr; }
	FILE *f = _fdopen(fd, wr ? "wb" : "rb");
	if (!f) _close(fd);
	return f;
#elif defined(_WIN32)
	std::wstring wm(mode, mode + std::strlen(mode));
	return _wfopen(P(path).c_str(), wm.c_str());
#else
	return std::fopen(path.c_str(), mode);
#endif
}

static std::string lower(std::string s)
{
	for (auto &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
	return s;
}

uint32_t crc32_of(const uint8_t *d, size_t n)
{
	return uint32_t(mz_crc32(MZ_CRC32_INIT, d, n));
}

bool read_whole_file(const std::string &path, std::vector<uint8_t> &out)
{
	FILE *f = fopen_u8(path, "rb");
	if (!f) return false;
	std::fseek(f, 0, SEEK_END);
	long n = std::ftell(f);
	std::fseek(f, 0, SEEK_SET);
	if (n < 0) { std::fclose(f); return false; }
	out.resize(size_t(n));
	size_t got = n ? std::fread(out.data(), 1, size_t(n), f) : 0;
	std::fclose(f);
	return got == size_t(n);
}

bool make_dirs(const std::string &dir)
{
#ifdef NBAJAM_FROMAPP
	fs::path p = P(dir), cur;
	for (auto &part : p)
	{
		cur /= part;
		if (cur == cur.root_path() || cur == cur.root_name()) continue;
		CreateDirectoryFromAppW(cur.wstring().c_str(), nullptr);   // fails harmlessly if it exists
	}
	WIN32_FILE_ATTRIBUTE_DATA a;
	return GetFileAttributesExFromAppW(p.wstring().c_str(), GetFileExInfoStandard, &a) && (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
#else
	std::error_code ec;
	fs::create_directories(P(dir), ec);
	return fs::is_directory(P(dir), ec);
#endif
}

bool write_whole_file(const std::string &path, const std::vector<uint8_t> &data)
{
	make_dirs(u8s(P(path).parent_path()));
	FILE *f = fopen_u8(path, "wb");
	if (!f) return false;
	size_t w = data.empty() ? 0 : std::fwrite(data.data(), 1, data.size(), f);
	std::fclose(f);
	return w == data.size();
}

bool file_exists(const std::string &path)
{
#ifdef NBAJAM_FROMAPP
	WIN32_FILE_ATTRIBUTE_DATA a;
	return GetFileAttributesExFromAppW(W(path).c_str(), GetFileExInfoStandard, &a) && !(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
#else
	std::error_code ec;
	return fs::is_regular_file(P(path), ec);
#endif
}

// one folder's entries (no recursion)
struct dir_entry { std::string name, full, ext; bool is_dir; uint64_t size; };
static std::vector<dir_entry> list_dir(const std::string &dir)
{
	std::vector<dir_entry> out;
#ifdef NBAJAM_FROMAPP
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileExFromAppW((P(dir) / L"*").wstring().c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0);
	if (h == INVALID_HANDLE_VALUE) return out;
	do
	{
		fs::path name(fd.cFileName);
		std::string n = u8s(name);
		if (n == "." || n == "..") continue;
		out.push_back({ n, u8s(P(dir) / name), lower(u8s(name.extension())), (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0,
		                (uint64_t(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow });
	} while (FindNextFileW(h, &fd));
	FindClose(h);
#else
	std::error_code ec;
	if (!fs::is_directory(P(dir), ec)) return out;
	for (auto &it : fs::directory_iterator(P(dir), ec))
	{
		bool d = it.is_directory(ec);
		if (!d && !it.is_regular_file(ec)) continue;
		out.push_back({ u8s(it.path().filename()), u8s(it.path()), lower(u8s(it.path().extension())), d, d ? 0 : uint64_t(it.file_size(ec)) });
	}
#endif
	return out;
}

// miniz on our own FILE* (so that the *FromApp path above is used for zips too)
static bool zip_open(mz_zip_archive &zip, FILE *&f, const std::string &path)
{
	f = fopen_u8(path, "rb");
	if (!f) return false;
	if (mz_zip_reader_init_cfile(&zip, f, 0, 0)) return true;
	std::fclose(f);
	f = nullptr;
	return false;
}
static void zip_close(mz_zip_archive &zip, FILE *f)
{
	mz_zip_reader_end(&zip);
	if (f) std::fclose(f);
}

std::string path_join(const std::string &a, const std::string &b)
{
	return u8s(P(a) / P(b));
}

void rom_pool::add(const entry &e, const std::string &name)
{
	m_byname.emplace(lower(name), e);
	m_bycrc.emplace(e.crc, e);
}

void rom_pool::add_dir(const std::string &dir)
{
	for (const auto &e : list_dir(dir))
	{
		if (e.is_dir) continue;
		if (e.ext == ".zip") { add_zip(e.full); continue; }
		if (e.size > 64 * 1024 * 1024) continue;
		std::vector<uint8_t> d;
		if (!read_whole_file(e.full, d)) continue;
		add(entry{ e.full, "", crc32_of(d.data(), d.size()), d.size() }, e.name);
	}
}

void rom_pool::add_tree(const std::string &dir, int depth)
{
	for (const auto &e : list_dir(dir))
	{
		if (e.is_dir)
		{
			if (depth > 0 && e.name[0] != '.') add_tree(e.full, depth - 1);
			continue;
		}
		if (e.ext == ".zip") { add_zip(e.full); continue; }
		auto sz = e.size;
		bool romlike = sz == 0x20000 || sz == 0x80000 || sz == 0x100000 || sz == 0x200000 || (e.ext == ".irw" && sz < 16 * 1024 * 1024);
		if (!romlike) continue;
		std::vector<uint8_t> d;
		if (!read_whole_file(e.full, d)) continue;
		add(entry{ e.full, "", crc32_of(d.data(), d.size()), d.size() }, e.name);
	}
}

void rom_pool::add_zip(const std::string &zippath)
{
	mz_zip_archive zip{};
	FILE *f = nullptr;
	if (!zip_open(zip, f, zippath)) return;
	unsigned n = mz_zip_reader_get_num_files(&zip);
	for (unsigned i = 0; i < n; i++)
	{
		mz_zip_archive_file_stat st;
		if (!mz_zip_reader_file_stat(&zip, i, &st) || st.m_is_directory) continue;
		std::string name = st.m_filename;
		auto slash = name.find_last_of("/\\");
		std::string base = slash == std::string::npos ? name : name.substr(slash + 1);
		add(entry{ zippath, name, uint32_t(st.m_crc32), size_t(st.m_uncomp_size) }, base);
	}
	zip_close(zip, f);
}

bool rom_pool::load(const entry &e, std::vector<uint8_t> &out)
{
	if (e.zipname.empty()) return read_whole_file(e.path, out);
	mz_zip_archive zip{};
	FILE *f = nullptr;
	if (!zip_open(zip, f, e.path)) return false;
	size_t sz = 0;
	void *p = mz_zip_reader_extract_file_to_heap(&zip, e.zipname.c_str(), &sz, 0);
	bool ok = p != nullptr;
	if (ok) { out.assign(static_cast<uint8_t *>(p), static_cast<uint8_t *>(p) + sz); mz_free(p); }
	zip_close(zip, f);
	return ok;
}

bool rom_pool::has(const std::string &name, uint32_t crc)
{
	if (crc && m_bycrc.count(crc)) return true;
	return !name.empty() && m_byname.count(lower(name));
}

bool rom_pool::get(const std::string &name, uint32_t crc, std::vector<uint8_t> &out)
{
	if (crc)
	{
		auto r = m_bycrc.equal_range(crc);
		for (auto it = r.first; it != r.second; ++it)
			if (load(it->second, out)) return true;
	}
	if (!name.empty())
	{
		auto it = m_byname.find(lower(name));
		if (it != m_byname.end() && load(it->second, out)) return true;
	}
	return false;
}
