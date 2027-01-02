// luban.cli.examples: command lines that can be given as they are, by the command they are of. A case reads each of them, so that
// none is left behind when a command changes.
export module luban.cli.examples;

import std;
export import luban.climodel;

export namespace luban {

std::vector<climodel::spec::Example> examples_of(std::string_view command);

}  // namespace luban

module :private;

namespace luban {

namespace {

struct Of {
    std::string_view                                            command;
    std::vector<std::pair<std::string_view, std::string_view>>  lines;
};

const std::vector<Of>& all() {
    static const std::vector<Of> those {
        {"run", {{"luban run -- make test", "a command, as a run"}, {"luban run --branch -- make test", "on a branch: the project stays as it is"}, {"luban run --in confined -- ./script.sh", "with nothing of yours but the project"},
                 {"luban run omp", "an agent"}, {"luban run --detach --time 30m -- make world", "it goes on by itself, for half an hour at most"}, {"luban run -C ../app -- make test", "in another directory"}}},
        {"ps", {{"luban ps", "what runs now"}, {"luban ps --all", "what has ended as well, and waits to be taken"}, {"luban stop $(luban ps --ids)", "their numbers, for another command"}}},
        {"show", {{"luban show 12", "a run"}, {"luban show agent/dev", "an agent"}, {"luban show service/runs", "a service of luban's, with the end of its log"}}},
        {"attach", {{"luban attach 12", "its terminal; Ctrl-\\ leaves it, and it goes on"}}},
        {"stop", {{"luban stop 12", "a run, with all it started"}, {"luban stop 12 14 15", "several of them"}, {"luban stop box", "all that runs in the system box"}, {"luban stop --all", "everything"}}},
        {"wake", {{"luban wake 12", "a run that sleeps goes on"}}},
        {"move", {{"luban move 12 study", "it goes on at your other device, with its files and its session"}, {"luban move study:12", "and comes here"}}},
        {"windows", {{"luban windows 12", "which windows it has"}, {"luban windows 12 attach", "on this desktop, until the command ends"}, {"luban windows study:12 attach", "of a run at another of your devices"}, {"luban windows 12 see window.png", "a picture of the newest"}, {"luban windows 12 click 120 40", "as a person clicks"}, {"luban windows 12 type \"dear reader\"", "as a person types"}}},
        {"diff", {{"luban diff 12", "every change"}, {"luban diff 12 --names", "which files"}}},
        {"take", {{"luban take 12", "into the project"}, {"luban take 12 14", "of several runs, each by itself"}, {"luban take 12 --files", "without the commits"}, {"luban take --undo 12", "back out of the project"}}},
        {"drop", {{"luban drop 12", "what it changed on its branch is gone"}, {"luban drop $(luban ps --undecided --ids)", "of all that wait for your word"}}},
        {"new", {{"luban new box", "luban's own system"}, {"luban new desk --edition desktop", "one with a desktop"}, {"luban new box --dry-run", "what it would be made of"}}},
        {"enter", {{"luban enter box", "its shell; `exit` leaves it"}, {"luban enter box --temp", "to try something and leave nothing"}}},
        {"ls", {{"luban ls", "all of them"}, {"luban ls box", "those with box in their name"}}},
        {"status", {{"luban status", "luban and xlings here"}, {"luban status box --check", "a system, and whether something runs in it"}}},
        {"upgrade", {{"luban upgrade box --dry-run", "what would change"}, {"luban upgrade box", "to the newest"}}},
        {"rm", {{"luban rm box", "the system, with every file in it"}}},
        {"search", {{"luban search desktop", "what is about it"}}},
        {"rollback", {{"luban rollback box", "to the generation before"}, {"luban rollback box --to 24", "to that one"}}},
        {"config", {{"luban config box", "how runs are in it"}, {"luban config box --write", "in a file you can change"}}},
        {"export", {{"luban export box box.luban", "to have it on another computer"}, {"luban export box box.iso", "to start a computer from"}}},
        {"import", {{"luban import box.luban", "with the name it had"}, {"luban import box.luban --name other", "with another name"}}},
        {"write", {{"luban write box.iso /dev/sdb", "over that whole drive"}}},
        {"may", {{"luban may", "what waits for you"}, {"luban may 4", "all of what it asks for"}, {"luban may g123456", "one permission in full"}}},
        {"allow", {{"luban allow 4", "once"}, {"luban allow 4 --for 2h", "as often as it is asked for two hours"}, {"luban allow 4 --admin", "once, and the like is the admin's to answer from now on"}, {"luban allow study:4", "a question of your node study"}}},
        {"deny", {{"luban deny 4", "no; or no longer"}, {"luban deny g3fa9c1", "a grant of may.toml no longer holds"}}},
        {"admin", {{"luban admin", "Ctrl-\\ leaves it"}}},
        {"agent", {{"luban agent", "all of them"}, {"luban agent new dev --purpose \"write tests\" -- omp", "one that has a name"}, {"luban agent tell dev the build is red", "a line at its terminal"}}},
        {"agent new", {{"luban agent new dev --purpose \"write tests\" -- omp", "started with `luban run --as dev`"}, {"luban agent new ops --when always --tick 30m -- omp", "it is always there, and looks around every half hour"}}},
        {"agent set", {{"luban agent set dev -- codex", "another program; it stays the same agent"}, {"luban agent set dev --standby study --lease 10m", "it goes on at study when this computer is lost"}}},
        {"agent tell", {{"luban agent tell dev the build is red", "it is told who says so"}}},
        {"agent fork", {{"luban agent fork dev docs --about git -- omp", "with what dev knows about git"}}},
        {"agent keys", {{"luban agent keys dev", "its name and its keys"}, {"luban agent keys dev --bring safe", "the next key is back"}}},
        {"agent export", {{"luban agent export dev ./dev --with-key", "to go on with it on another computer"}}},
        {"agent import", {{"luban agent import ./dev", "go on with it here"}}},
        {"agent takeover", {{"luban agent takeover", "those that can go on here"}, {"luban agent takeover dev", "its computer is lost"}}},
        {"skill", {{"luban skill", "those that fit"}, {"luban skill new unstick --description \"when the build hangs\" --run fix.sh --check check.sh", "a draft"}, {"luban skill check unstick", "whether it works"}}},
        {"skill new", {{"luban skill new unstick --description \"when the build hangs\" --run fix.sh --check check.sh", "a draft, until its check passes"}}},
        {"recall", {{"luban recall run.stop", "what is known about stopping runs"}, {"luban recall --cases", "problems, and what was done"}}},
        {"remember", {{"luban remember \"stop the service first\" --about run.stop --why \"it holds the port\"", "for the next time"}, {"luban remember --useful 3", "that one helped"}}},
        {"forget", {{"luban forget 3", "one of yours"}}},
        {"node", {{"luban node", "this node, and the others"}, {"luban node pair", "on both computers: they are of one owner from then on"}}},
        {"node pair", {{"luban node pair", "on both computers, within five minutes"}, {"luban node pair 192.168.1.10:7411", "where they do not find each other"}}},
        {"node set", {{"luban node set --called study", "what it is called"}, {"luban node set --listen 0.0.0.0:7411 --at home.example.org:7411", "others can come in"}, {"luban node set --lets domain", "your other nodes may do here what you may"}}},
        {"node card", {{"luban node card dev", "for whoever is to write to the agent dev"}, {"luban node card --owner", "for a node that is to be yours"}}},
        {"at", {{"luban at study ps", "what runs there"}, {"luban at study attach 12", "a terminal there, seen from here"}, {"luban at study:work/app run --detach -- make test", "in a directory there"}}},
        {"host", {{"luban host", "what this run may have of it"}, {"luban host -- git push", "a command there, with this terminal"}, {"luban host open https://example.org", "in the browser there"}}},
        {"host port", {{"luban host port 5432", "at 127.0.0.1:5432 of this run, until Ctrl-C"}}},
        {"port", {{"luban port study:3000", "at 127.0.0.1:3000 here, until Ctrl-C"}, {"luban port study:3000 8080", "at another port here"}}},
        {"matter", {{"luban matter", "all of them"}, {"luban matter propose --to review --about code.review \"look at this patch\"", "ask an agent here"}, {"luban matter close 3f6aca32", "it is what was asked for"}}},
        {"matter propose", {{"luban matter propose --to review --about code.review \"look at this patch\"", "ask somebody"}, {"luban matter propose --about code.fix --days 7 \"the port is taken\"", "an open task"}}},
        {"matter deliver", {{"luban matter deliver 3f6aca32 --file fix.patch \"it was the port\"", "words, and a file"}}},
        {"matter close", {{"luban matter close 3f6aca32", "accepted"}, {"luban matter close 3f6aca32 --failed \"it does not build\"", "and why not"}}},
        {"matter say", {{"luban matter say ada \"thank you\"", "nothing is expected"}, {"luban matter say ada --hears code.fix", "they tell you of open tasks about it"}}},
        {"task", {{"luban task --about code", "those about code"}}},
        {"work", {{"luban work ada", "what ada did, and what others found"}, {"luban work redo ada 5b1c0f --result fix.patch", "whether it holds"}}},
        {"work publish", {{"luban work publish --result fix.patch --criterion oanet-files.okso \"the fix\"", "with the program that checks it"}}},
        {"relation", {{"luban relation --agent dev", "whom dev has to do with"}, {"luban relation set ada --about code --times 5 --agent dev", "five times in thirty days without asking you"}}},
        {"relation set", {{"luban relation set ada --about code --times 5 --agent dev", "five times in thirty days without asking you"}}},
        {"me", {{"luban me", "who you are, and what waits for you"}, {"luban me --json", "for a program"}}},
        {"notify", {{"luban notify the release is out", "it stands in `luban me` until it is seen"}}},
        {"events", {{"luban events --wait", "the next one"}}},
        {"services", {{"luban services", "which run"}, {"luban services restart runs", "a new one"}}},
        {"debug", {{"luban debug", "the crashes there were, as problems"}, {"luban debug 12", "all that is known of how a program of run 12 crashed"}, {"luban debug again 12", "run it once more, with the files it began with"}}},
        {"debug again", {{"luban debug again 12", "the same command in the same environment; nothing it changes stays"}}},
        {"tradeoff", {{"luban tradeoff", "all of them, and what is chosen"}, {"luban tradeoff xfs.spare", "what it gives, and what it costs"}}},
        {"tradeoff rules", {{"luban tradeoff rules", "what you wrote, and what holds now"}}},
        {"tradeoff rule", {{"luban tradeoff rule \"large builds\" --on run.started --if \"run.command is make*\" --set xfs.spare=on", "as long as one runs"}, {"luban tradeoff rule \"little room\" --on disk --if \"disk.free < 10%\" --for 5m --set xfs.size=1G", "as long as it is so"}, {"luban tradeoff rule \"large builds\" --remove", "it is no more"}}},
        {"tradeoff set", {{"luban tradeoff set xfs.spare on", "the next branch is made at once"}, {"luban tradeoff set xfs.age 30d", "what is kept for branches stays a month"}, {"luban tradeoff set xfs.spare default", "as if nobody had chosen"}}},
        {"link", {{"luban run --link home --in vm -- sh", "a machine on the network home"}, {"luban link move 12 none", "its cable is out"}}},
        {"setup", {{"luban setup", "prepare what an administrator does once"}, {"luban setup --check", "what this system can do"}, {"luban setup --language zh", "the help in Chinese"}, {"luban setup --spare on", "the next branch is made at once"}, {"luban setup --try move", "an experiment is on"}, {"luban setup --undo", "remove what luban keeps"}}},
    };
    return those;
}

}  // namespace

std::vector<climodel::spec::Example> examples_of(std::string_view command) {
    const auto of = std::ranges::find(all(), command, &Of::command);
    if (of == all().end()) return {};
    return of->lines | std::views::transform([](const auto& line) { return climodel::spec::Example{std::string{line.first}, std::string{line.second}}; }) | std::ranges::to<std::vector>();
}

}  // namespace luban
