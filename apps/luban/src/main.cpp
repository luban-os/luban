// luban: the program.
import std;
import luban.cli.commands;
import mcpplibs.os.env;

int main() {
    auto words = mcpplibs::os::env::arguments();
    if (!words.empty()) words.erase(words.begin());
    int status = 1;
    // Whoever reads what is written may have had enough of it, as `head` has: nothing is said of that.
    try { status = luban::luban(std::move(words)); } catch (const std::system_error& e) {
        if (!std::string_view{e.what()}.contains("write formatted output")) throw;    // as std::print has it
    }
    // Some of its threads may be waiting for an answer still: they end with it, and nothing they use is taken from them before.
    std::cout.flush();
    std::fflush(nullptr);
    std::_Exit(status);
}
