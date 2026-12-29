// luban: the program.
import std;
import luban.cli.commands;
import luban.cli.output;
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
    if (!luban::hand_over() && status == 0) status = 1;
    std::_Exit(status);
}
