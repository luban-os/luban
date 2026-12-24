// luban: the program.
import std;
import luban.run.commands;
import mcpplibs.os.env;

int main() {
    auto words = mcpplibs::os::env::arguments();
    if (!words.empty()) words.erase(words.begin());
    const int status = luban::run::luban(std::move(words));
    // Some of its threads may be waiting for an answer still: they end with it, and nothing they use is taken from them before.
    std::cout.flush();
    std::fflush(nullptr);
    std::_Exit(status);
}
