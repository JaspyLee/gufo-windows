#ifndef GUFO_CORE_PLATFORM_WIN32_COMPAT_HPP_
#define GUFO_CORE_PLATFORM_WIN32_COMPAT_HPP_

#if defined(_WIN32)

#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <sys/stat.h>
#include <windows.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

#ifndef _SSIZE_T_DEFINED
#define _SSIZE_T_DEFINED
using ssize_t = std::ptrdiff_t;
#endif

#ifndef STDIN_FILENO
#define STDIN_FILENO 0
#endif
#ifndef STDOUT_FILENO
#define STDOUT_FILENO 1
#endif
#ifndef STDERR_FILENO
#define STDERR_FILENO 2
#endif

#ifndef O_RDONLY
#define O_RDONLY _O_RDONLY
#endif
#ifndef O_WRONLY
#define O_WRONLY _O_WRONLY
#endif
#ifndef O_RDWR
#define O_RDWR _O_RDWR
#endif
#ifndef O_CREAT
#define O_CREAT _O_CREAT
#endif
#ifndef O_TRUNC
#define O_TRUNC _O_TRUNC
#endif
#ifndef O_APPEND
#define O_APPEND _O_APPEND
#endif
#ifndef O_EXCL
#define O_EXCL _O_EXCL
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef O_DSYNC
#define O_DSYNC 0
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0
#endif
#ifndef O_DIRECTORY
#define O_DIRECTORY 0x100000
#endif

#ifndef AT_SYMLINK_NOFOLLOW
#define AT_SYMLINK_NOFOLLOW 0x100
#endif
#ifndef RENAME_NOREPLACE
#define RENAME_NOREPLACE 1
#endif

#ifndef LOCK_SH
#define LOCK_SH 1
#endif
#ifndef LOCK_EX
#define LOCK_EX 2
#endif
#ifndef LOCK_NB
#define LOCK_NB 4
#endif
#ifndef LOCK_UN
#define LOCK_UN 8
#endif

#ifndef S_IRUSR
#define S_IRUSR _S_IREAD
#endif
#ifndef S_IWUSR
#define S_IWUSR _S_IWRITE
#endif
#ifndef S_IXUSR
#define S_IXUSR _S_IEXEC
#endif
#ifndef S_IRWXU
#define S_IRWXU (_S_IREAD | _S_IWRITE | _S_IEXEC)
#endif
#ifndef S_IRWXG
#define S_IRWXG 0
#endif
#ifndef S_IRWXO
#define S_IRWXO 0
#endif
#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif
#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif
#ifndef S_ISLNK
#define S_ISLNK(m) (((m) & 0xF0000u) == 0xA0000u)
#endif

#ifndef PROT_READ
#define PROT_READ 1
#endif
#ifndef PROT_WRITE
#define PROT_WRITE 2
#endif
#ifndef MAP_SHARED
#define MAP_SHARED 1
#endif
#ifndef MAP_PRIVATE
#define MAP_PRIVATE 2
#endif
#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS 0x20
#endif
#ifndef MAP_FAILED
#define MAP_FAILED (reinterpret_cast<void*>(-1))
#endif

#ifndef MADV_SEQUENTIAL
#define MADV_SEQUENTIAL 2
#endif
#ifndef MADV_WILLNEED
#define MADV_WILLNEED 3
#endif
#ifndef MADV_DONTNEED
#define MADV_DONTNEED 4
#endif
#ifndef MADV_POPULATE_READ
#define MADV_POPULATE_READ 22
#endif

#ifndef _SC_PAGESIZE
#define _SC_PAGESIZE 30
#endif
#ifndef _SC_NPROCESSORS_ONLN
#define _SC_NPROCESSORS_ONLN 84
#endif

namespace gufo::win32_compat {

struct StatInfo {
  std::uint64_t st_dev{0};
  std::uint64_t st_ino{0};
  std::uint32_t st_mode{0};
  std::uint32_t st_nlink{1};
  std::uint32_t st_uid{0};
  std::int64_t st_size{0};
  struct timespec st_mtim{0, 0};
  struct timespec st_ctim{0, 0};
};

inline struct timespec filetime_to_timespec(const FILETIME& ft) noexcept {
  const std::uint64_t t100 =
      (static_cast<std::uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
  constexpr std::uint64_t kEpochDiff100ns = 116444736000000000ULL;
  if (t100 < kEpochDiff100ns) {
    return {0, 0};
  }
  const std::uint64_t unix100 = t100 - kEpochDiff100ns;
  return {static_cast<time_t>(unix100 / 10000000ULL),
          static_cast<long>((unix100 % 10000000ULL) * 100ULL)};
}

inline void populate_stat_from_by_handle_info(
    const BY_HANDLE_FILE_INFORMATION& info, StatInfo* out) noexcept {
  out->st_dev = info.dwVolumeSerialNumber;
  out->st_ino = (static_cast<std::uint64_t>(info.nFileIndexHigh) << 32) |
                info.nFileIndexLow;
  out->st_nlink = info.nNumberOfLinks ? info.nNumberOfLinks : 1U;
  out->st_uid = 0;
  out->st_size = static_cast<std::int64_t>(
      (static_cast<std::uint64_t>(info.nFileSizeHigh) << 32) |
      info.nFileSizeLow);
  out->st_mtim = filetime_to_timespec(info.ftLastWriteTime);
  out->st_ctim = filetime_to_timespec(info.ftCreationTime);
  std::uint32_t mode = S_IRUSR | S_IWUSR;
  if (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
    mode |= 0xA0000u;
  } else if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
    mode |= _S_IFDIR | S_IXUSR;
  } else {
    mode |= _S_IFREG;
  }
  out->st_mode = mode;
}

inline int stat_path_info(const std::filesystem::path& p,
                          StatInfo* out) noexcept {
  if (!out) {
    errno = EINVAL;
    return -1;
  }
  *out = StatInfo{};
  const DWORD attrs = GetFileAttributesW(p.c_str());
  if (attrs == INVALID_FILE_ATTRIBUTES) {
    const DWORD err = GetLastError();
    errno = (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)
                ? ENOENT
                : EACCES;
    return -1;
  }
  const DWORD flags =
      FILE_FLAG_BACKUP_SEMANTICS |
      ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) ? FILE_FLAG_OPEN_REPARSE_POINT
                                              : 0);
  HANDLE h = CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES,
                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         nullptr, OPEN_EXISTING, flags, nullptr);
  if (h != INVALID_HANDLE_VALUE) {
    BY_HANDLE_FILE_INFORMATION info{};
    const BOOL ok = GetFileInformationByHandle(h, &info);
    CloseHandle(h);
    if (ok) {
      populate_stat_from_by_handle_info(info, out);
      return 0;
    }
  }
  WIN32_FILE_ATTRIBUTE_DATA fad{};
  if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fad)) {
    errno = ENOENT;
    return -1;
  }
  out->st_size = static_cast<std::int64_t>(
      (static_cast<std::uint64_t>(fad.nFileSizeHigh) << 32) |
      fad.nFileSizeLow);
  out->st_mtim = filetime_to_timespec(fad.ftLastWriteTime);
  out->st_ctim = filetime_to_timespec(fad.ftCreationTime);
  out->st_nlink = 1;
  out->st_uid = 0;
  std::uint32_t mode = S_IRUSR | S_IWUSR;
  if (fad.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
    mode |= 0xA0000u;
  } else if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
    mode |= _S_IFDIR | S_IXUSR;
  } else {
    mode |= _S_IFREG;
  }
  out->st_mode = mode;
  return 0;
}

struct DirFdTable {
  static constexpr int kBase = 0x40000000;
  std::mutex mu;
  int next_id{kBase};
  std::unordered_map<int, std::filesystem::path> dirs;

  static DirFdTable& Instance() {
    static DirFdTable table;
    return table;
  }
};

inline bool is_dir_fd(int fd) noexcept { return fd >= DirFdTable::kBase; }

inline int open_dir(const std::filesystem::path& p) noexcept {
  std::error_code ec;
  if (!std::filesystem::exists(p, ec)) {
    errno = ENOENT;
    return -1;
  }
  if (!std::filesystem::is_directory(p, ec)) {
    errno = ENOTDIR;
    return -1;
  }
  auto& tbl = DirFdTable::Instance();
  std::lock_guard<std::mutex> lock(tbl.mu);
  const int id = tbl.next_id++;
  tbl.dirs.emplace(id, p.lexically_normal());
  return id;
}

inline bool get_dir_path(int fd, std::filesystem::path* out) noexcept {
  auto& tbl = DirFdTable::Instance();
  std::lock_guard<std::mutex> lock(tbl.mu);
  auto it = tbl.dirs.find(fd);
  if (it == tbl.dirs.end()) {
    errno = EBADF;
    return false;
  }
  *out = it->second;
  return true;
}

inline long sysconf(int name) noexcept {
  SYSTEM_INFO si{};
  GetSystemInfo(&si);
  if (name == _SC_PAGESIZE) {
    return si.dwPageSize ? static_cast<long>(si.dwPageSize) : 4096L;
  }
  if (name == _SC_NPROCESSORS_ONLN) {
    return si.dwNumberOfProcessors ? static_cast<long>(si.dwNumberOfProcessors)
                                   : 1L;
  }
  return -1L;
}

inline int open_bin(const char* path, int flags, int mode = 0644) noexcept {
  if (flags & O_DIRECTORY) {
    return open_dir(std::filesystem::path(path));
  }
  const int crt_flags = (flags & ~O_DIRECTORY) | _O_BINARY;
  return _open(path, crt_flags,
               (mode & 0200) ? (_S_IREAD | _S_IWRITE) : _S_IREAD);
}

inline int open_bin_path(const std::filesystem::path& path, int flags,
                         int mode = 0644) noexcept {
  if (flags & O_DIRECTORY) {
    return open_dir(path);
  }
  const int crt_flags = (flags & ~O_DIRECTORY) | _O_BINARY;
  return _wopen(path.c_str(), crt_flags,
                (mode & 0200) ? (_S_IREAD | _S_IWRITE) : _S_IREAD);
}

inline int openat_compat(int dirfd, const char* name, int flags,
                         int mode = 0644) noexcept {
  std::filesystem::path base;
  if (!get_dir_path(dirfd, &base)) {
    return -1;
  }
  return open_bin_path(base / name, flags, mode);
}

inline int mkdirat_compat(int dirfd, const char* name,
                          int /*mode*/ = 0700) noexcept {
  std::filesystem::path base;
  if (!get_dir_path(dirfd, &base)) {
    return -1;
  }
  const auto target = base / name;
  std::error_code ec;
  if (std::filesystem::exists(target, ec)) {
    errno = EEXIST;
    return -1;
  }
  if (!std::filesystem::create_directory(target, ec)) {
    errno = ec ? EIO : EEXIST;
    return -1;
  }
  return 0;
}

inline int unlinkat_compat(int dirfd, const char* name,
                           int /*flags*/ = 0) noexcept {
  std::filesystem::path base;
  if (!get_dir_path(dirfd, &base)) {
    return -1;
  }
  return _wunlink((base / name).c_str());
}

inline int renameat_compat(int olddirfd, const char* oldname, int newdirfd,
                           const char* newname,
                           unsigned int flags = 0) noexcept {
  std::filesystem::path old_base, new_base;
  if (!get_dir_path(olddirfd, &old_base) || !get_dir_path(newdirfd, &new_base)) {
    return -1;
  }
  const auto src = old_base / oldname;
  const auto dst = new_base / newname;
  const DWORD mv_flags =
      (flags & RENAME_NOREPLACE) ? 0 : MOVEFILE_REPLACE_EXISTING;
  if (MoveFileExW(src.c_str(), dst.c_str(), mv_flags)) {
    return 0;
  }
  const DWORD err = GetLastError();
  if (err == ERROR_ALREADY_EXISTS || err == ERROR_FILE_EXISTS) {
    errno = EEXIST;
  } else if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
    errno = ENOENT;
  } else {
    errno = EIO;
  }
  return -1;
}

inline int fstat_compat(int fd, StatInfo* out) noexcept {
  if (is_dir_fd(fd)) {
    std::filesystem::path base;
    if (!get_dir_path(fd, &base)) {
      return -1;
    }
    return stat_path_info(base, out);
  }
  HANDLE h = reinterpret_cast<HANDLE>(_get_osfhandle(fd));
  if (h == INVALID_HANDLE_VALUE) {
    errno = EBADF;
    return -1;
  }
  BY_HANDLE_FILE_INFORMATION info{};
  if (!GetFileInformationByHandle(h, &info)) {
    errno = EIO;
    return -1;
  }
  populate_stat_from_by_handle_info(info, out);
  return 0;
}

inline int fstatat_compat(int dirfd, const char* name, StatInfo* out,
                          int /*flags*/ = 0) noexcept {
  std::filesystem::path base;
  if (!get_dir_path(dirfd, &base)) {
    return -1;
  }
  return stat_path_info(base / name, out);
}

inline int flock_compat(int fd, int op) noexcept {
  if (is_dir_fd(fd)) {
    return 0;
  }
  HANDLE h = reinterpret_cast<HANDLE>(_get_osfhandle(fd));
  if (h == INVALID_HANDLE_VALUE) {
    errno = EBADF;
    return -1;
  }
  OVERLAPPED ov{};
  if (op & LOCK_UN) {
    if (!UnlockFileEx(h, 0, MAXDWORD, MAXDWORD, &ov)) {
      const DWORD err = GetLastError();
      if (err != ERROR_NOT_LOCKED) {
        errno = EIO;
        return -1;
      }
    }
    return 0;
  }
  DWORD flags = 0;
  if (op & LOCK_EX) {
    flags |= LOCKFILE_EXCLUSIVE_LOCK;
  }
  if (op & LOCK_NB) {
    flags |= LOCKFILE_FAIL_IMMEDIATELY;
  }
  if (!LockFileEx(h, flags, 0, MAXDWORD, MAXDWORD, &ov)) {
    const DWORD err = GetLastError();
    errno = (err == ERROR_LOCK_VIOLATION) ? EWOULDBLOCK : EIO;
    return -1;
  }
  return 0;
}

inline bool list_dir_entries(int dirfd, std::vector<std::string>* out) {
  std::filesystem::path base;
  if (!get_dir_path(dirfd, &base)) {
    return false;
  }
  std::error_code ec;
  out->clear();
  for (const auto& entry : std::filesystem::directory_iterator(base, ec)) {
    out->push_back(entry.path().filename().string());
  }
  if (ec) {
    errno = EIO;
    return false;
  }
  return true;
}

inline int close_fd(int fd) noexcept {
  if (is_dir_fd(fd)) {
    auto& tbl = DirFdTable::Instance();
    std::lock_guard<std::mutex> lock(tbl.mu);
    return tbl.dirs.erase(fd) ? 0 : -1;
  }
  return _close(fd);
}

inline ssize_t read_fd(int fd, void* buf, std::size_t n) noexcept {
  const unsigned int chunk =
      n > 0x40000000u ? 0x40000000u : static_cast<unsigned int>(n);
  return _read(fd, buf, chunk);
}

inline ssize_t write_fd(int fd, const void* buf, std::size_t n) noexcept {
  const unsigned int chunk =
      n > 0x40000000u ? 0x40000000u : static_cast<unsigned int>(n);
  return _write(fd, buf, chunk);
}

inline std::int64_t lseek_fd(int fd, std::int64_t offset, int whence) noexcept {
  return _lseeki64(fd, offset, whence);
}

inline ssize_t pread_fd(int fd, void* buf, std::size_t count,
                        std::int64_t offset) noexcept {
  HANDLE h = reinterpret_cast<HANDLE>(_get_osfhandle(fd));
  if (h == INVALID_HANDLE_VALUE) {
    errno = EBADF;
    return -1;
  }
  std::size_t done = 0;
  auto* dst = static_cast<std::uint8_t*>(buf);
  while (done < count) {
    const std::size_t rem = count - done;
    const DWORD chunk = rem > 0x40000000u ? 0x40000000u : static_cast<DWORD>(rem);
    OVERLAPPED ov{};
    const std::uint64_t pos = static_cast<std::uint64_t>(offset) + done;
    ov.Offset = static_cast<DWORD>(pos & 0xFFFFFFFFULL);
    ov.OffsetHigh = static_cast<DWORD>(pos >> 32);
    DWORD got = 0;
    if (!ReadFile(h, dst + done, chunk, &got, &ov)) {
      const DWORD err = GetLastError();
      if (err == ERROR_HANDLE_EOF) {
        break;
      }
      errno = EIO;
      return done > 0 ? static_cast<ssize_t>(done) : -1;
    }
    if (got == 0) {
      break;
    }
    done += got;
  }
  return static_cast<ssize_t>(done);
}

inline ssize_t pwrite_fd(int fd, const void* buf, std::size_t count,
                         std::int64_t offset) noexcept {
  HANDLE h = reinterpret_cast<HANDLE>(_get_osfhandle(fd));
  if (h == INVALID_HANDLE_VALUE) {
    errno = EBADF;
    return -1;
  }
  std::size_t done = 0;
  const auto* src = static_cast<const std::uint8_t*>(buf);
  while (done < count) {
    const std::size_t rem = count - done;
    const DWORD chunk = rem > 0x40000000u ? 0x40000000u : static_cast<DWORD>(rem);
    OVERLAPPED ov{};
    const std::uint64_t pos = static_cast<std::uint64_t>(offset) + done;
    ov.Offset = static_cast<DWORD>(pos & 0xFFFFFFFFULL);
    ov.OffsetHigh = static_cast<DWORD>(pos >> 32);
    DWORD put = 0;
    if (!WriteFile(h, src + done, chunk, &put, &ov)) {
      errno = EIO;
      return done > 0 ? static_cast<ssize_t>(done) : -1;
    }
    done += put;
  }
  return static_cast<ssize_t>(done);
}

inline int fsync_fd(int fd) noexcept {
  if (is_dir_fd(fd)) {
    return 0;
  }
  return _commit(fd);
}

inline int ftruncate_fd(int fd, std::int64_t size) noexcept {
  return _chsize_s(fd, size) == 0 ? 0 : -1;
}

inline void* mmap_ro(std::size_t length, int prot, int flags, int fd,
                     std::int64_t offset) noexcept {
  if ((flags & MAP_ANONYMOUS) != 0 || fd < 0) {
    void* p = VirtualAlloc(nullptr, length, MEM_RESERVE | MEM_COMMIT,
                           (prot & PROT_WRITE) ? PAGE_READWRITE : PAGE_READONLY);
    return p ? p : MAP_FAILED;
  }
  HANDLE fh = reinterpret_cast<HANDLE>(_get_osfhandle(fd));
  if (fh == INVALID_HANDLE_VALUE) {
    return MAP_FAILED;
  }
  const DWORD flProtect =
      (prot & PROT_WRITE) ? PAGE_READWRITE : PAGE_READONLY;
  const DWORD access =
      (prot & PROT_WRITE)
          ? ((flags & MAP_PRIVATE) ? FILE_MAP_COPY : FILE_MAP_WRITE)
          : FILE_MAP_READ;
  HANDLE mh = CreateFileMappingW(fh, nullptr, flProtect, 0, 0, nullptr);
  if (!mh) {
    return MAP_FAILED;
  }
  const auto off = static_cast<std::uint64_t>(offset);
  void* ptr = MapViewOfFile(mh, access, static_cast<DWORD>(off >> 32),
                            static_cast<DWORD>(off & 0xFFFFFFFFULL), length);
  CloseHandle(mh);
  return ptr ? ptr : MAP_FAILED;
}

inline int munmap_view(void* addr, std::size_t /*length*/) noexcept {
  if (!addr || addr == MAP_FAILED) {
    return 0;
  }
  if (UnmapViewOfFile(addr)) {
    return 0;
  }
  if (VirtualFree(addr, 0, MEM_RELEASE)) {
    return 0;
  }
  return -1;
}

inline int madvise_noop(void* /*addr*/, std::size_t /*len*/,
                        int /*advice*/) noexcept {
  return 0;
}

inline int setenv_compat(const char* name, const char* value,
                         int overwrite) noexcept {
  if (!overwrite && std::getenv(name) != nullptr) {
    return 0;
  }
  return _putenv_s(name, value ? value : "");
}

inline struct tm* gmtime_r_compat(const time_t* t, struct tm* out) noexcept {
  return gmtime_s(out, t) == 0 ? out : nullptr;
}

inline struct tm* localtime_r_compat(const time_t* t, struct tm* out) noexcept {
  return localtime_s(out, t) == 0 ? out : nullptr;
}

}  // namespace gufo::win32_compat

#endif  // _WIN32
#endif  // GUFO_CORE_PLATFORM_WIN32_COMPAT_HPP_
