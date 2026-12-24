// An image of a root (xlings convergence design §5.4): what `luban export` writes -- a directory,
// a tarball, an ext4 disk, a bootable drive or qcow2, a live ISO. The system home the image carries
// is its content owner's to write (`xlings subos __export-home`); the root around it, its machine
// state, its owner file, its boot configuration and the image's format are this module's.
export module luban.service.image;

import std;
import luban.service.events;
import luban.service.port;

export namespace luban::service::image {

namespace fs = std::filesystem;

struct Request {
    std::string name;
    fs::path out;
    std::string flag;          // --rootfs | --tar | --disk | --drive | --qcow2 | --iso
    std::string size{"4G"};
    std::string boot;          // a boot profile (virt, generic, or ns:name)
    fs::path kernel;           // a kernel image instead of the root's own
    bool with_data{false};     // /root, /home, /var, /srv, /opt too
    fs::path logical;          // the system's home as it sees it (/xlings in its own userland); empty: `home`
};

// `home` is where the system's files are (its domain's home, for one in its own userland); the
// request's `logical` is that home as the system sees it, the path the image carries it at.
int write(const fs::path& home, const Request& request, const Port& port, const Sink& sink);

}  // namespace luban::service::image
