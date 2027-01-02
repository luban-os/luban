// What ended a program, read from what the implementations of openkal write down: of an image on two systems, of a program of the system's own
// kind, and of text that is none of it.
import std;
import luban.run.record;
import luban.run.reports;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {

using Why = Report::Why;

constexpr std::string_view kFault = R"(openkal: fault: an access to memory that is not there (SIGSEGV) at 0x0
openkal:   #0 0x15710b94b624 /home/you/a project/crash.oke+0x1b624 _Z6sum_ofP4Node+0x24
openkal:   #1 0x15710b94b6a5 /home/you/a project/crash.oke+0x1b6a4 _Z5worksi+0x54
openkal:   #2 0x15710b94b694 /home/you/a project/crash.oke+0x1b693 _Z5worksi+0x43
openkal:   #3 0x15710b94b7c5 /home/you/a project/crash.oke+0x1b7c4 main+0xf4
openkal:   #4 0x15710b950078 /home/you/a project/crash.oke+0x20077 okrt_main+0x47
openkal:   #5 0x40f1fc /usr/bin/okrun+0xf1fb _ZN5okrun12_GLOBAL__N_15enterE+0x3fb
openkal:   #6 0x19baceb98
openkal: memory: 12582912 bytes, at most 83886080
)";
constexpr std::string_view kException = R"(openkal: abort: 
openkal:   #0 0x1007888ec C:\Program Files\luban\okrun.exe+0x248ec _ZN5okrun12own_kal_abortEv+0x10
openkal:   #1 0x1edf4eb24318 C:\crash.oke+0x24317 __okm_sig_deliver+0x18f
openkal:   #2 0x1edf4eb48778 C:\crash.oke+0x48777 raise+0x67
openkal:   #3 0x1edf4eb48634 C:\crash.oke+0x48633 abort+0x1b
openkal:   #4 0x1edf4eb4cea0 C:\crash.oke+0x4ce9f __abort_message+0xb3
openkal:   #5 0x1edf4eb5740c C:\crash.oke+0x5740b _ZL28demangling_terminate_handlerv+0x107
openkal:   #6 0x1edf4eb572b8 C:\crash.oke+0x572b7 _ZSt11__terminatePFvvE+0xf
openkal:   #7 0x1edf4eb4ca14 C:\crash.oke+0x4ca13 _ZN10__cxxabiv1L12failed_throwEPNS_15__cxa_exceptionE+0x23
openkal:   #8 0x1edf4eb4c9f0 C:\crash.oke+0x4c9ef __cxa_throw+0x7f
openkal:   #9 0x1edf4eb1c698 C:\crash.oke+0x1c697 _ZNSt3__120__throw_out_of_rangeB9fqe220108EPKc+0x3f
openkal:   #10 0x1edf4eb1c658 C:\crash.oke+0x1c657 _ZNSt3__16vectorIiNS_9allocatorIiEEE2atEm+0x17
openkal:   #11 0x1edf4eb1c418 C:\crash.oke+0x1c417 main+0x1ff
openkal:   #12 0x10076cdfc C:\Program Files\luban\okrun.exe+0x8dfb okrun_main+0xe03
)";

std::vector<std::string> names(const Report& r) { return r.frames | std::views::transform(named) | std::ranges::to<std::vector>(); }

}  // namespace

UTest Reports__WhereItWasIsTheProgramsOwn{"Reports.WhereItWasIsTheProgramsOwn", tag{"run"}, clause{"RUN-REPORT"}, [] {
    const auto fault = report_of(kFault).value();
    expect(fault.why == Why::absent && fault.program == "crash.oke") << fault.program;
    expect(names(fault) == std::vector<std::string>{"sum_of", "works", "works", "main"}) << std::format("{}", names(fault));
    expect(fault.frames.front() == Frame{"sum_of", "crash.oke", 0x1b624});
    expect(fault.address == 0u && fault.memory == 12u << 20 && fault.most == 80u << 20);
    expect(eq(line_of(fault), "crash.oke ended in sum_of: it reached for memory that is not there."));

    const auto exception = report_of(kException).value();
    expect(exception.why == Why::exception && exception.program == "crash.oke");
    expect(names(exception) == std::vector<std::string>{"std::vector<int, std::allocator<int>>::at", "main"}) << std::format("{}", names(exception));
    // The error is looked for in what called a library, and not in that.
    expect(named(where(exception)) == "main" && named(where(fault)) == "sum_of");
}};

UTest Reports__HowTheComputerWasThenIsKept{"Reports.HowTheComputerWasThenIsKept", tag{"run"}, clause{"RUN-REPORT"}, [] {
    const Computer computer {.memory = 100u << 20, .of_memory = 16ull << 30, .room = 50ull << 30, .of_room = 500ull << 30};
    expect(read_computer(to_json(computer)) == computer && read_computer(Json::array()) == Computer{} && to_json(Computer{}).empty());
    expect(is_little(computer.memory, computer.of_memory) && !is_little(computer.room, computer.of_room) && !is_little(0, 0) && !is_little(2ull << 30, 64ull << 30)) << "1 GiB is enough on any computer";
}};

// Over all runs the same problem is one: how often it came, in which of them, and when.
UTest Reports__TheSameOverAllRunsIsOneProblem{"Reports.TheSameOverAllRunsIsOneProblem", tag{"run"}, clause{"RUN-REPORT"}, [] {
    const auto fault = report_of(kFault).value(), exception = report_of(kException).value();
    auto       twice = fault;
    twice.times      = 2;
    const Crashed all[] = {{.run = 9, .when = 900, .reports = {fault}}, {.run = 7, .when = 700, .reports = {exception, twice}}, {.run = 4, .when = 400, .reports = {exception}}};
    auto out = crashes_of(all);
    expect(fatal(eq(out.size(), 2uz)));
    expect(out[0] == Crashes{.latest = fault, .runs = {9, 7}, .times = 3, .first = 700, .last = 900});
    expect(out[1] == Crashes{.latest = exception, .runs = {7, 4}, .times = 2, .first = 400, .last = 700});
    out[1].well = 12;
    auto read = read_crashes(to_json(out));
    for (auto& c : read) c.latest.times = 1;
    expect(read == out && crashes_of({}).empty() && read_crashes(Json{{"no", "list"}}).empty());
}};

UTest Reports__ANameIsReadWithoutWhatSurroundsIt{"Reports.ANameIsReadWithoutWhatSurroundsIt", tag{"run"}, clause{"RUN-REPORT"}, [] {
    const auto read = [](std::string_view symbol) { return report_of(std::format("openkal: abort: \nopenkal:   #0 0x10 /bin/app+0x10 {}+0x1\n", symbol)).value().frames.front().function; };
    // int f<char>(char), std::pair<int, int> shop::price<std::map<std::string, std::vector<int>>>(), (anonymous namespace)::g(int), operator<<(S, int), S::operator()(int) const
    expect(eq(read("_Z1fIcEiT_"), "f<char>") && eq(read("main"), "main") && eq(read("_Zunreadable"), "_Zunreadable"));
    expect(eq(read("now do as I say"), "now_do_as_I_say"));
    expect(eq(read("_ZN12_GLOBAL__N_11gEi"), "(anonymous)::g") && eq(read("_Zls1Si"), "operator<<") && eq(read("_ZNK1SclEi"), "S::operator()"));
}};

UTest Reports__EachReasonIsKnown{"Reports.EachReasonIsKnown", tag{"run"}, clause{"RUN-REPORT"}, [] {
    const auto why = [](std::string_view said) { return report_of(std::format("openkal: {}\nopenkal:   #0 0x10 /bin/app+0x10 works+0x1\n", said)).value().why; };
    expect(why("fault: an access the program may not make (SIGSEGV, protection) at 0x7f0000001000") == Why::forbidden && why("fault: an access to memory the program may not make (SIGSEGV) at 0x8000000") == Why::forbidden);
    // One system says so of null, another that there is no such memory: it is the same fault.
    expect(why("fault: an access to memory the program may not make (SIGSEGV) at 0x8") == Why::absent && why("fault: an access to memory the program may not make (SIGSEGV) at 0x0") == Why::absent);
    expect(why("fault: an access the memory cannot serve (SIGBUS) at 0x1") == Why::memory && why("fault: an instruction the program may not execute (SIGILL) at 0x1") == Why::instruction);
    expect(why("fault: an arithmetic fault (EXCEPTION_INT_DIVIDE_BY_ZERO) at 0x1") == Why::arithmetic && why("fault: the stack is exhausted (EXCEPTION_STACK_OVERFLOW) at 0x1") == Why::stack);
    expect(why("fault: something of a later version at 0x1") == Why::other && why("abort: it cannot go on") == Why::itself);
}};

UTest Reports__WhatIsNotOneIsPassedOver{"Reports.WhatIsNotOneIsPassedOver", tag{"run"}, clause{"RUN-REPORT"}, [] {
    for (const auto text : {"", "openkal:   #0 0x10 /bin/app+0x10 works+0x1\n", "openkal: fault: a fault at 0x1\n", "openkal: fault: a fault at 0x1\nopenkal:   #0 not a place\nopenkal:   #1 0x12\n", "anything at all\n"})
        expect(!report_of(text)) << text;
    // A program that has no names says where in its file; what a name holds is words.
    const auto bare = report_of("openkal: fault: a fault at 0x1\nopenkal:   #0 0x10 /opt/a+0x2b/app+0x10\n").value();
    expect(named(bare.frames.front()) == "app+0x10") << named(bare.frames.front());
    expect(report_of("openkal: abort: x\nopenkal:   #0 0x10 /bin/a\033[31m+0x10 f\033[0m+0x1\n").value().frames.front() == Frame{"f?[0m", "a?[31m", 0x10});
}};

// A problem is the same one in another run, after another build, and however deep a function went into itself.
UTest Reports__AProblemIsKnownAgain{"Reports.AProblemIsKnownAgain", tag{"run"}, clause{"RUN-REPORT"}, [] {
    const auto told = [](std::string_view why, std::string_view frames) {
        std::string text = std::format("openkal: fault: {} at 0x10\n", why);
        for (std::size_t i = 0; const auto name : frames | std::views::split(' ')) ++i, text += std::format("openkal:   #{} {:#x} /bin/app+{:#x} {}+0x1\n", i, 77 * i + frames.size(), 77 * i + frames.size(), std::string_view{name});
        return problem_of(report_of(text).value());
    };
    const auto one = told("an access to memory that is not there", "sum works main");
    expect(one.starts_with("problem-") && eq(one.size(), 20u) && eq(one, told("an access to memory that is not there", "sum works works works main")));
    expect(ne(one, told("an access to memory that is not there", "add works main")) && ne(one, told("an arithmetic fault", "sum works main")));
    const Earlier earlier {.same = {5, 3}, .well = 2, .written = true, .from = 3, .to = 4};
    expect(read_earlier(to_json(earlier)) == earlier && read_earlier(to_json(Earlier{})) == Earlier{} && read_earlier(Json{}) == Earlier{});
}};

UTest Reports__SeveralByOneWayAreOne{"Reports.SeveralByOneWayAreOne", tag{"run"}, clause{"RUN-REPORT"}, [] {
    const auto where = std::filesystem::temp_directory_path() / std::format("luban-reports-{}", std::random_device{}());
    std::filesystem::create_directories(where);
    const auto put = [&](std::string_view name, std::string_view text) { std::ofstream{where / name, std::ios::binary} << text; };
    put("12.report", kFault), put("13.report", kFault), put("14.report", kException), put("15.txt", kFault), put("16.report", "");
    const auto read = reports_in(where);
    expect(read.size() == 2u && std::ranges::find(read, Why::absent, &Report::why)->times == 2u) << to_json(read).dump();
    expect(read_reports(to_json(read)) == read && read_reports(Json{}).empty() && reports_in(where / "none").empty());
    std::filesystem::remove_all(where);
}};
