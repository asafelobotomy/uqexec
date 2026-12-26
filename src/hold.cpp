// uqexec-hold DIR [IDLE]: the one program that stays in an app's process room (pidspace.h).
// The room lasts as long as its first program does, so this is that program: it does nothing
// but wait until no other program has been in the room for IDLE seconds (20), and then leaves.
// Plain C++, no Qt: it runs in a sandbox that holds /usr and nothing else.
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
// Programs in the room besides the sandbox's own first one (pid 1) and this one.
int others()
{
    DIR *d = opendir("/proc");
    if (!d)
        return 0;
    int n = 0;
    const long self = getpid();
    while (const dirent *e = readdir(d)) {
        char *end = nullptr;
        const long pid = strtol(e->d_name, &end, 10);
        if (end != e->d_name && *end == '\0' && pid != 1 && pid != self)
            ++n;
    }
    closedir(d);
    return n;
}

// A launch says it is coming by touching this file, before its program is in the room.
bool fresh(const std::string &path, int secs)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 && time(nullptr) - st.st_mtime < secs;
}

std::string slurp(const std::string &path)
{
    std::string out;
    if (FILE *f = fopen(path.c_str(), "r")) {
        char buf[256];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0)
            out.append(buf, n);
        fclose(f);
    }
    return out;
}
} // namespace

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: uqexec-hold DIR [IDLE]\n");
        return 2;
    }
    const std::string dir = argv[1], record = dir + "/keeper", pending = dir + "/pending";
    const int idle = argc > 2 && atoi(argv[2]) > 0 ? atoi(argv[2]) : 20;
    const int coming = idle < 5 ? idle : 5; // a launch is in the room well within this
    for (int quiet = 0;;) {
        sleep(1);
        if (others() > 0 || fresh(pending, coming)) {
            quiet = 0;
            continue;
        }
        if (++quiet < idle)
            continue;
        // Leaving: the record goes first, so a launch that comes now makes a new room. One that
        // read the record a moment ago has touched `pending`: then the record is put back.
        const std::string was = slurp(record);
        unlink(record.c_str());
        sleep(1);
        if (others() == 0 && !fresh(pending, coming))
            return 0;
        if (FILE *f = fopen(record.c_str(), "w")) {
            fwrite(was.data(), 1, was.size(), f);
            fclose(f);
        }
        quiet = 0;
    }
}
