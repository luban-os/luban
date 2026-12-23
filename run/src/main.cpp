// luban: the program (run/README.md).
import std;
import luban.run.commands;
import mcpplibs.os.env;

int main() {
    auto words = mcpplibs::os::env::arguments();
    if (!words.empty()) words.erase(words.begin());
    return luban::run::luban(std::move(words));
}
