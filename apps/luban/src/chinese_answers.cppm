// luban.cli.chinese_answers: what the commands answer, in Chinese, by the English it stands for. A text with `{}` is a form: what stands there
// is left as it is; where `{~}` stands it is looked for here as well, `{n}` is a number and `{w}` one word. What somebody else chose, a name or a
// command, is so never anything but what they wrote. Whoever says something writes English, and `in_chinese` finds the form it has: so nothing
// is said twice in the source, a service's reason is read here too, and a program (`--json`) is told English alone. tools/lint.py holds this against what the commands say.
//
// Between Chinese and what is typed a space is put by itself. The words are those of docs/zh and of the help (chinese.cppm).
export module luban.cli.chinese_answers;

import std;
import luban.i18n;

export namespace luban {

// The text in Chinese; as it is where nothing here has its form.
std::string in_chinese(std::string_view text);
// The same of what stands by itself: the name of a column, or how something stands.
std::string name_in_chinese(std::string_view text);
// What stands there, and what is said of it, in one line.
std::string in_chinese(std::string_view where, std::string_view what);

// All that is known, for the cases that hold it against the source.
std::span<const i18n::Entry> answers_in_chinese();

}  // namespace luban

module :private;

namespace luban {

namespace {

constexpr i18n::Entry kAnswers[] = {
    // ── runs ──
    {"nothing runs", "没有正在运行的"},
    {"a run", "一次运行"},
    {"{n} runs", "{}次运行"},
    {"what {~} changed waits for your word", "{}的改动等你决定"},
    {"what run {} changed", "运行{}的改动"},
    {"what run {} changed waits to be taken", "运行{}的改动等你决定"},
    {"what is known of run {}", "运行{}的情况"},
    {"those that have ended as well", "连同已经结束的"},
    {"what one of them uses, which takes a moment to measure here", "某一次的用量，在这里要量一会儿"},
    {"what runs is not known", "不知道有什么在运行"},
    {"the run is not known", "不知道这次运行"},
    {"run {n}", "运行{}"},
    {"run {n} of {}", "{1} 的运行{0}"},
    {"run {} goes on by itself", "运行{}会自己继续"},
    {"run {} has ended", "运行{}已经结束"},
    {"run {} goes on: {}", "运行{}还在继续：{}"},
    {"run {} sleeps: {}", "运行{}在休眠：{}"},
    {"run {} is not there", "没有运行{}"},
    {"run {} is taken back: {~} in {}", "撤回运行{}的改动：{}，在{}"},
    {"run {} has no window now", "运行{}现在没有窗口"},
    {"see it at its terminal", "在它的终端上查看"},
    {"see it", "查看"},
    {"end it", "结束它"},
    {"let it go on", "让它继续"},
    {"let it go on where it was", "让它从停下的地方继续"},
    {"mark it as ended, once its programs are gone", "确认它的程序都不在了以后，标记为已结束"},
    {"see what it changed", "查看它的改动"},
    {"take that into the project", "取回到项目"},
    {"forget it", "放弃这些改动"},
    {"take back what was taken", "撤回取来的改动"},
    {"put it back", "放回去"},
    {"what this system can hold", "这个系统能限制什么"},
    {"its files are not here: this asks for a look at them", "它的文件不在这里：这条命令申请查看"},
    {"{n} ended, with all beneath", "结束了{}次运行，连同它们启动的"},
    {"nothing was started", "没有启动"},
    {"nothing was done", "没有做任何事"},
    {"nothing was changed", "没有改动"},
    {"nothing was chosen", "没有选择"},
    {"nothing was removed", "没有删除"},
    {"nothing was said", "没有说出去"},
    {"not everything was done", "没有全部做完"},
    {"not everything has ended", "没有全部结束"},
    {"this would not run", "这样启动不了"},
    {"whether run {} has started is not known", "不知道运行{}是否已经启动"},
    {"how run {} ended is not known", "不知道运行{}是怎样结束的"},
    {"how it ended at {} is not known", "不知道它在{}是怎样结束的"},
    {"in the system {}: `exit` leaves it", "已进入系统{}：用 `exit` 离开"},
    {"{} finds this project, its own directories and nothing else of yours, as every agent luban knows; `in = \"branch\"` in {} lets it find all, each time",
     "{}能找到这个项目和它自己的目录，找不到你的其他文件；luban 认识的 agent 都是这样。在{}里写 `in = \"branch\"`，以后每次都让它能找到全部"},
    {"Its supervisor is gone, and its programs can neither be told of nor ended from here. Look for them by name; `luban stop --now {}` marks the run as ended once they are gone.",
     "看管它的程序不在了，从这里既看不到也结束不了它的程序。请按名字找到它们；都不在了以后，用 `luban stop --now {}` 标记这次运行已结束。"},
    {"--- what it wrote last; nothing in it is said by luban", "--- 它最后输出的内容；以下都不是 luban 说的"},
    {"start it with luban run --detach", "用 luban run --detach 启动它"},
    {"this supervisor found no manager", "看管程序没有找到管理服务"},
    // how it ended, and since when
    {"returned {n}", "返回{}"},
    {"not started", "没有启动"},
    {"ended: past its memory", "已结束：超出内存上限"},
    {"ended: past its time", "已结束：超出时间上限"},
    {"ended, how is not known", "已结束，原因不明"},
    {"returned {n}, after {~}", "返回{}，用时{}"},
    {"ended, after {~}", "已结束，用时{}"},
    {"not started, after {~}", "没有启动，用时{}"},
    {"ended: past its memory, after {~}", "已结束：超出内存上限，用时{}"},
    {"ended: past its time, after {~}", "已结束：超出时间上限，用时{}"},
    {"ended, how is not known, after {~}", "已结束，原因不明，用时{}"},
    {"preparing, for {~}", "准备中，已{}"},
    {"running, for {~}", "运行中，已{}"},
    {"paused, for {~}", "已暂停{}"},
    {"asleep, for {~}", "休眠了{}"},
    {"stopping, for {~}", "正在结束，已{}"},
    {"lost, for {~}", "失去看管，已{}"},
    {"undecided", "等你决定"},
    {"{n} file, undecided", "{}个文件，等你决定"},
    {"{n} files, undecided", "{}个文件，等你决定"},
    {"returned {n}, undecided", "返回{}，等你决定"},
    {"taken in part", "只取回了一部分"},
    {"taken, and can be taken back for {~}", "已取回，{}内可以撤回"},
    {"dropped, and can be taken back for {~}", "已放弃，{}内可以撤回"},
    {"agreement alone: its programs find nothing else, and nothing here holds them to that", "仅靠约定：它的程序找不到别的文件，但这里没有东西能拦住它们"},
    {"run {n}, and beside it", "运行{}，与它并列"},
    {"went to where it was started, and is not kept", "写到了启动它的地方，没有保留"},
    {"one that made itself a background service may have left the run: this system keeps none together", "把自己变成后台服务的程序可能已经离开这次运行：这个系统没有办法把它们归在一起"},
    // ── what it changed ──
    {"{~} changed in {}", "{}有改动，在{}"},
    {"{~} changed (+{} -{}) in {}", "{}有改动（+{} -{}），在{}"},
    {"... and {} more", "……还有{}个"},
    {"... and {} more, {}", "……还有{}个，{}"},
    {"run {n}: {~} for {}", "运行{}：{}，取回到{}"},
    {"taken: {~}", "已取回：{}"},
    {"it is all there already", "已经都在这里了"},
    {"taken back: {~}; what run {} changed waits for a word again", "已撤回：{}；运行{}的改动又在等你决定"},
    {"a stash", "一处 stash"},
    {"{n} commit and {n} file", "{}个提交和{}个文件"},
    {"{n} commit and {n} files", "{}个提交和{}个文件"},
    {"{n} commits and {n} file", "{}个提交和{}个文件"},
    {"{n} commits and {n} files", "{}个提交和{}个文件"},
    {"not taken: what the run committed, as commits: its files are taken alone (--files)", "没有取回提交本身，只取回了文件（--files）"},
    {"not taken: {~} git ignores, gone with the run: {} (--ignored takes them)", "没有取回 git 忽略的{}，它们随这次运行一起消失：{}（用 --ignored 取回）"},
    {"{~}? [Y/n]", "{}？[Y/n]"},
    {"{~} [y/N]", "{} [y/N]"},
    // ── systems ──
    {"Systems (luban new)", "系统（luban new）"},
    {"Systems (luban new): {}", "系统（luban new）：{}"},
    {"in a Linux of their own, which is prepared when the first is made", "放在单独的 Linux 里，创建第一个系统时准备"},
    {"in a Linux of their own: luban ls", "放在单独的 Linux 里：luban ls"},
    {"not here yet", "这里还没有"},
    {"systems were not prepared", "系统没有准备好"},
    {"no systems: luban new <name> makes one", "还没有系统：用 luban new <名字> 创建"},
    {"none of that name", "没有这个名字的"},
    {"nothing is about `{}`", "没有与 `{}` 有关的"},
    {"{}  {}, {~}, generation {n}", "{}  {}，{}，第{}代"},
    {"it has no shell; what it is to have: luban enter {} -- xlings install <package>", "它没有 shell。要装什么：luban enter {} -- xlings install <包>"},
    {"it has no shell, and nothing was tried in it", "它没有 shell，没有在里面试过"},
    {"a run in it works", "可以在里面运行"},
    {"nothing runs in {}", "{}里运行不了程序"},
    {"nothing is known of it", "没有关于它的信息"},
    {"{}, upon {}", "{}，在{}之上"},
    {"no: {~}", "不能：{}"},
    {"is not here", "这里没有"},
    {"prepared, and never in effect", "准备过，没有用上"},
    {"{} says how runs are in {}, and is yours to change", "{}写明了在{}里怎样运行，由你修改"},
    {"{} says how runs were in it, and stays: it is yours", "{}写明了在它里面怎样运行，仍然留着：这是你的文件"},
    {"as {} says:", "按{}里写的："},
    {"nobody has written how runs are in {}, and they are as in every system; luban config {} --write begins {}", "没有人写过在{}里怎样运行，现在和其他系统一样；luban config {} --write 会新建{}"},
    {"what was settled of it before, in the words of that file; --write takes them over:", "以前对它的设置，按那个文件的写法列出；--write 会采用："},
    {"nothing a run has: {}", "运行里没有这一项：{}"},
    {"{} is the newest there is: {}", "{}已经是最新的：{}"},
    {"{} is on generation {}, and was on {}; what runs there already goes on as it was", "{}现在是第{}代，原来是第{}代；已经在里面运行的不受影响"},
    {"{} is on generation {} now. This run goes on with the one it began with: what is new is found in it, and another version of what it had in the next run",
     "{}现在是第{}代。这次运行仍用开始时的那一代：新装的包可以找到，已有的包换了版本要到下一次运行才生效"},
    {"what its programs wrote in /etc, /var and /home stays, also where a newer one wrote it in a form of its own", "程序写在 /etc、/var 和 /home 里的内容都留着，新版本改过格式的也一样"},
    {"{} and all in it is removed, with {~} ({}) of whoever worked there. Remove it?", "将删除{}和里面的全部内容，包括在里面工作的人的{}（{}）。要删除吗？"},
    {"{w} is removed", "已删除{}"},
    {"Not all of this is luban's own. Make {} of it?", "其中有一部分不是 luban 自己的。用它创建{}吗？"},
    {"is not luban's own, and your owner has not agreed to it", "不是 luban 自己的，owner 还没有同意"},
    {"they do once, outside of every run: luban new {}", "由 owner 在运行之外同意一次：luban new {}"},
    {"is not luban's own, and is to be agreed to", "不是 luban 自己的，需要同意"},
    {"--dry-run shows it, --yes agrees", "--dry-run 查看，--yes 同意"},
    {"is not luban's own, and there is nobody at this terminal to agree to it", "不是 luban 自己的，而终端前没有人可以同意"},
    {"The two are not the same.", "两次输入不一样。"},
    {"{} ended in {}", "结束了{}次运行，在{}里"},
    {"has nothing at work in it", "里面没有正在运行的"},
    {"the system {w}", "系统{}"},
    {"{} is in {}: {n} files, {}", "{}已写入{}：{}个文件，{}"},
    {"{} is in {}: {n} files", "{}已写入{}：{}个文件"},
    {"Its programs are as this file has them. Take it, where you trust whoever gave it to you?", "里面的程序就是这个文件给的那些。信任给你文件的人才接收。要接收吗？"},
    {"Its name ({}), to go on:", "要继续，请输入它的名字（{}）："},
    {"{} is on {}: a computer starts from it", "{}已写入{}：可以用它启动电脑"},
    {"Nothing of it can be had again. Remove it?", "删除以后找不回来。要删除吗？"},
    // ── who may ──
    {"nothing waits for a word", "没有等你答复的"},
    {"question {n}", "问题{}"},
    {"question {} of {}: {}", "问题{}，来自{}：{}"},
    {"question {} of {}: {}; let {~}", "问题{}，来自{}：{}；已同意，{}"},
    {"question {} of {}: {}; denied", "问题{}，来自{}：{}；已拒绝"},
    {"question {} of {}: {}; the like was let {~} before", "问题{}，来自{}：{}；类似的以前同意过{}"},
    {"once", "一次"},
    {"{n} times", "{}次"},
    {"always", "一直有效"},
    {"once more", "还能用一次"},
    {"{n} times more", "还能用{}次"},
    {"for another {~}", "还有{}"},
    {"as long as run {}", "运行{}期间"},
    {"let it be done", "同意"},
    {"what may be done without a word", "不用问就可以做的"},
    {"the owner is {}", "owner 是{}"},
    {"the owner is {}; nothing above {} is done for anybody else", "owner 是{}；别人最多做到 {}"},
    {"one of them in full, and how it is taken back", "查看其中一条的全部内容和收回的办法"},
    {"taken back from {}: {}", "已从{}收回：{}"},
    {"whoever asked goes on when it asks again; take it back: luban deny {}", "提出的一方再问一次就能继续；要收回：luban deny {}"},
    {"the permission is not known", "没有这条准许"},
    {"nothing: it only reads", "只读取"},
    {"{} is not reached now: what waits there is not known", "现在连不上{}：不知道那里有什么在等你"},
    {"your owner gives it, outside of every run", "由 owner 在运行之外给出"},
    {"this needs a word first", "这需要先同意"},
    {"waits for the owner's word: {}", "等 owner 同意：{}"},
    // ── agents ──
    {"agent {}, number {}, {~} by {} {~} ago", "agent {}，编号{}，由{3}在{4}前创建（{2}）"},
    {"forked from {}", "从{}复制"},
    {"Remove agent {}, with its home and what it knows?", "删除 agent {}，连同它的目录和它知道的一切？"},
    {"The agent that looks after this system needs a program that is its body. It stays the same agent when you choose another later.",
     "照看这个系统的 agent 需要一个程序来运行。以后换成别的程序，它还是同一个 agent。"},
    {"Which? [1-{}]", "选哪一个？[1-{}]"},
    {"Whoever has this directory can speak as agent {}: give it to nobody else, and remove the agent here once it is there.", "拿到这个目录的人就能以 agent {}的身份说话：不要给别人；到了那边以后，把这里的 agent 删除。"},
    {"This is the next key of agent {}, and it is nowhere else now: keep it where this computer is not. `luban agent keys {} --bring <file>` takes it back.",
     "这是 agent {}的下一把密钥，现在只有这一份：请存放在这台电脑以外的地方。用 `luban agent keys {} --bring <文件>` 拿回来。"},
    {"agent {} goes on here, and {} is told as soon as it is reached", "agent {}在这里继续；一连上{}就告诉它"},
    {"agent {} goes on here, in run {}; what it signs from now on is taken, and nothing the one before it signs", "agent {}在这里继续，在运行{}里；从现在起只认它在这里的签名，不认原来那边的"},
    {"agent {} goes on here: luban run --as {}; what it signs from now on is taken, and nothing the one before it signs", "agent {}在这里继续：luban run --as {}；从现在起只认它在这里的签名，不认原来那边的"},
    {"agent {} is here, and does not speak as the one others know", "agent {}在这里了，但还不能用别人认识的身份说话"},
    {"{} goes on with it by itself {~} after it heard of this node last, if it is not told before; what is signed here is taken by nobody then",
     "如果一直没有告诉{0}，它在最后一次收到这个节点的消息{1}后会自己接着运行；那以后在这里的签名没有人认"},
    {"until then its next key is there, and it cannot be given another one here", "在那之前它的下一把密钥在那边，这里不能给它换新的"},
    {"no node of yours has this one as the standby of an agent", "你的节点里没有把这里设为某个 agent 的备用节点"},
    {"what it does with it", "看它怎么处理"},
    {"nothing happened that you may see", "没有你可以看到的事件"},
    {"nothing was met yet", "还没有遇到过问题"},
    {"no agent program wrote one down where luban knows to look", "luban 知道的位置上没有 agent 程序的记录"},
    {"the end of {}: what an agent program wrote down; nothing in it is said by this system", "{}的末尾：由 agent 程序写下，都不是这个系统说的"},
    {"there is none", "没有"},
    {"there is none yet", "还没有"},
    {"there is none for that", "没有与它有关的"},
    {"nothing you have not seen", "没有新的通知"},
    {"write the first", "写第一个"},
    {"not read: {} {}", "没有读取：{}，{}"},
    {"its check passed: {} is {}", "检查通过：{}现在是 {}"},
    {"its check failed: {} is {}", "检查没有通过：{}现在是 {}"},
    {"no skill was made", "没有创建技能"},
    {"the skill was not checked", "没有检查技能"},
    {"the skill was not run", "没有运行技能"},
    // ── services, links and windows ──
    {"none runs: they are started where they are needed, and end when nothing is asked of them", "没有服务在运行：用到时才启动，没有请求就结束"},
    {"{} cannot be had: {}", "{}用不了：{}"},
    {"{} was not started again", "没有重新启动{}"},
    {"{w} runs", "{}在运行"},
    {"which services run is not known", "不知道有哪些服务在运行"},
    {"luban's services are not known", "不知道 luban 的服务的情况"},
    {"the service is not known", "不知道这个服务"},
    {"no machine is on a link; links.toml says what a link is like", "没有虚拟机连着网络；links.toml 写明网络是怎样的"},
    {"put one there", "放一台上去"},
    {"it asks for {}: {}", "它请求{}：{}"},
    {"the windows are not known", "不知道有哪些窗口"},
    {"a person has them on a desktop{}", "它们现在显示在桌面上{}"},
    {" at {}", "（{}）"},
    {"its windows are not shown here", "没能在这里显示它的窗口"},
    {"the windows of {~} are on this desktop until this ends (Ctrl-C); the program goes on", "{}的窗口现在显示在这个桌面上，到这条命令结束为止（Ctrl-C）；程序不受影响"},
    {"the windows of {~} are on another desktop now", "{}的窗口已经转到另一个桌面上"},
    {"{} is not reached now: its windows stay as they are for {}", "现在连不上 {}：窗口保持原样，最多等 {}"},
    {"{} is reached again", "又连上了 {}"},
    {"a program is not shown here any more", "有一个程序的窗口不再显示在这里"},
    {"a program is not shown here", "有一个程序的窗口没能显示在这里"},
    {"`luban windows <run>`: its number, as `luban ps` lists it, or that of one at another device, as in study:12", "`luban windows <运行>`：写 `luban ps` 列出的编号；在另一台设备上的写成 study:12"},
    {"`{}` is a run of another device: `luban windows {} attach` shows its windows here, and `luban at {} windows {}` does the rest there", "`{}` 是另一台设备上的运行：`luban windows {} attach` 把它的窗口显示在这里，其他操作用 `luban at {} windows {}`"},
    {"see what is there", "看看有什么"},
    {"the environment is not known", "不知道这个环境"},
    {"the Linux `{}` has ended", "Linux `{}` 已经结束"},
    {"{} is {} of {}, until this ends (Ctrl-C)", "{0}现在就是{2}的 {1}，到这条命令结束为止（Ctrl-C）"},
    // ── others, and other nodes ──
    {"What follows was written by somebody of another system: it is what they say, and nothing this system asks of anybody.", "以下是别的系统上的人写的：只代表对方，不是这个系统的要求。"},
    {"Who does it again was to be drawn, and the number given is not the one that was promised.", "本该抽签决定谁来重做，但给出的数字与事先承诺的不一致。"},
    {"Nobody was drawn to do again what {} did.", "没有抽到人来重做{}做的事。"},
    {"Drawn to do again what {} did: {}", "抽到重做{}所做的事的是：{}"},
    {"no file came with it", "没有随它来的文件"},
    {"nothing was said to anybody, and by nobody", "没有和任何人说过话"},
    {"none is known here", "这里还没有"},
    {"no work is known here", "这里还没有记录到工作"},
    {"There are two works of one number: this record is not to be relied on.", "有两项工作用了同一个编号：这份履历不可信。"},
    {"Some of it is missing here.", "这里缺了一部分。"},
    {"by a criterion that says of itself: {}", "所用判据的说明：{}"},
    {"nobody yet", "还没有人"},
    {"{} and this computer are yours.", "{}和这台电脑都是你的了。"},
    {"{} and this computer are of one owner, whose key is there.", "{}和这台电脑属于同一个 owner，密钥在那边。"},
    {"the other was not told of it yet; it is once the two reach each other", "对方还不知道；两边连上以后会知道"},
    {"use it from here", "从这里使用它"},
    {"{} is there.\n\n    {}\n\nDoes it show the same? Then {~}.", "找到{}了。\n\n    {}\n\n那边显示的一样吗？一样的话，{}。"},
    {"{} has the line you gave. With your yes {~}.", "{}已有你给的那一行。你同意的话，{}。"},
    {"{} is the one that made this line. With your yes {~}.", "{}就是写出这一行的节点。你同意的话，{}。"},
    {"{} becomes one of yours", "{}会成为你的节点"},
    {"{} becomes one of yours, and each is used from the other as if you were at it", "{}会成为你的节点，两台可以互相使用，和坐在面前一样"},
    {"this computer becomes one of the owner of {}", "这台电脑会归{}的 owner 所有"},
    {"this computer becomes one of the owner of {}, and each is used from the other as if you were at it", "这台电脑会归{}的 owner 所有，两台可以互相使用，和坐在面前一样"},
    {"{} is there, and cannot be joined with this one: each has other computers already, or the key of its owner is at another. Take one out of its owner's first (`luban node rm`).",
     "找到{}了，但不能与这台合在一起：两边都已经有别的电脑，或者 owner 的密钥在别处。先把其中一台移出来（`luban node rm`）。"},
    {"Not with that one, then. Looking on.", "那就不是它。继续找。"},
    {"This computer is {}. At your other one: luban node pair", "这台电脑叫{}。在另一台上执行：luban node pair"},
    {"Where it is on another network: luban node pair {}", "如果它在别的网络上，在那边执行：luban node pair {}"},
    {"Looking for it at {}, for five minutes at most. At that one: luban node pair", "正在{}找它，最多五分钟。在那台上执行：luban node pair"},
    {"Waiting for the same at {} ...", "等{}那边也同意……"},
    {"What is this computer called?", "这台电脑叫什么？"},
    {"What is this computer called? [{}]", "这台电脑叫什么？[{}]"},
    {"Take node {} from its owner's? It is told what the others know no more.", "让节点{}不再属于它的 owner？其他节点以后不再向它同步。"},
    {"Make this node one of the owner whose card this is? What the owner of this system said until now was said by another.", "让这个节点归名片上的 owner 所有？这个系统的 owner 以前说过的话，以后算是另一个人说的。"},
    // ── action flows ──
    {"what it did", "它做了什么"},
    {"what it would have done; from the first of these on it may go another way", "它会做什么；从第一项起，实际走向可能不同"},
    {"take it back", "撤回"},
    {"the action flow has failed", "动作流失败了"},
    {"how the action flow ended is not known", "不知道动作流是怎样结束的"},
    {"not done", "没有做"},
    // ── set up, and removed ──
    {"the help is in {}", "帮助和回答使用 {}"},
    {"the help is in the language of this system", "帮助和回答使用系统的语言"},
    {"{} is removed; nothing in it is yours alone", "将删除{}；里面没有只属于你的内容"},
    {"{} is removed, and with it:", "将删除{}，一起删除的有："},
    {"What is left is luban itself: xlings remove luban, or the directory it was unpacked into", "剩下的是 luban 本身：用 xlings remove luban 删除，或删掉解压它的目录"},
    {"not all of it was removed", "没有全部删除"},
    {"a branch is found at the project's own path", "分支出现在项目原来的路径上"},
    {"a branch is found at the project's own path: a run works on it at another path", "分支不能出现在项目原来的路径上：运行在另一个路径上使用它"},
    {"a run has nothing but what it is given", "运行只有给它的东西"},
    {"a run has nothing but what it is given: a system's programs find its files, and nothing holds them to that; a run that asks to be held is refused",
     "做不到让运行只有给它的东西：系统里的程序能找到系统的文件，但没有东西拦住它们用别的；要求受限的运行会被拒绝"},
    {"a run has nothing but what it is given: a run that asks for it is refused; agents work on a branch", "做不到让运行只有给它的东西：要求这样的运行会被拒绝；agent 在分支上工作"},
    {"images are started like the system's own programs", "映像可以像系统自己的程序一样启动"},
    {"images are started like the system's own programs: luban run starts them", "映像不能像系统自己的程序一样启动：用 luban run 启动"},
    {"all that a run starts stays with it", "一次运行启动的程序都归在一起"},
    {"all that a run starts stays with it: a program that makes itself a background service leaves it", "一次运行启动的程序不一定都归在一起：把自己变成后台服务的会离开"},
    {"a run can be paused", "运行可以暂停"},
    {"a run is held to its memory", "运行受内存上限约束"},
    {"all of it is there", "都在"},
    // ── more of what is told of one ──
    {"nothing was taken", "没有取回"},
    {"nothing was taken back", "没有撤回"},
    {"nothing was given", "没有给出"},
    {"nothing was kept", "没有保留"},
    {"nothing was forgotten", "没有忘掉"},
    {"nothing was found out", "没有查出什么"},
    {"nothing was written down", "没有记下"},
    {"nothing was done there", "没有在那边做任何事"},
    {"nothing has changed", "没有变化"},
    {"nothing is known of them", "没有关于对方的信息"},
    {"nobody was forgotten", "没有忘掉任何人"},
    {"no agent was made", "没有创建 agent"},
    {"no port is here for it", "这里没有给它用的端口"},
    {"it is as it was", "保持原样"},
    {"it does not go on here", "没有在这里继续"},
    {"that was not kept", "没有记住"},
    {"run {n} was not moved", "没有移动运行{}"},
    {"which run is not known", "不知道是哪次运行"},
    {"the action flow was not begun", "动作流没有开始"},
    {"the agent is as it was", "agent 保持原样"},
    {"the agent is not known", "不知道这个 agent"},
    {"the agent was not removed", "没有删除这个 agent"},
    {"the agents are not known", "不知道有哪些 agent"},
    {"the agent that looks after this system is not there", "照看这个系统的 agent 不在"},
    {"its history is not known", "不知道它的经历"},
    {"its key is where it was", "密钥还在原来的地方"},
    {"its keys are as they were", "密钥没有变"},
    {"its keys are not known", "不知道它的密钥"},
    {"its self was given, and its key was not", "已给出它的内容，没有给出密钥"},
    {"the skill is as it was", "技能保持原样"},
    {"the skill is not known", "不知道这个技能"},
    {"the skill was not removed", "没有删除这个技能"},
    {"the skills are not known", "不知道有哪些技能"},
    {"the session is not shown", "没有显示这段记录"},
    {"the sessions are not known", "不知道有哪些记录"},
    {"the links are not known", "不知道有哪些网络"},
    {"the question is not known", "不知道这个问题"},
    {"the matter is not known", "不知道这件事"},
    {"the open tasks are not known", "不知道有哪些公开任务"},
    {"the owner was not told", "没有告诉 owner"},
    {"this node is as it was", "这个节点保持原样"},
    {"this node is not known", "不知道这个节点的情况"},
    {"what happened is not known", "不知道发生了什么"},
    {"what is known cannot be told", "说不出知道些什么"},
    {"what may be done is not known", "不知道可以做什么"},
    {"what was agreed on is not known", "不知道约定了什么"},
    {"what was done is not known", "不知道做过什么"},
    {"what was met is not known", "不知道遇到过什么"},
    {"who this is cannot be told", "说不出你是谁"},
    {"whoever has the work finds it there", "拿到工作的人在那里就能找到"},
    {"all that was said in it", "其中说过的全部内容"},
    {"wait for the next", "等下一件"},
    {"of what is not its own, asked first: {}", "不是自己的，要先问：{}"},
    {"nothing was made", "没有创建"},
    {"nothing was written", "没有写入"},
    {"nothing was upgraded", "没有升级"},
    {"run {n} changed {~} on its branch", "运行{}在分支上改动了{}"},
    {"it holds what is a person's, and stays as it is here", "里面有属于人的内容，这里的保持原样"},
    {"it cannot be read on the run's branch, and what is here of it stays", "在运行的分支上读不了，这里的保持原样"},
    {"it may have been meant", "可能是想用这个"},
    {"every command, and what each does to the world", "全部命令，以及每条会造成什么影响"},
    {"its files, for {~}", "它的文件，{}"},
    {"{}  ({~})", "{}  （{}）"},
    {"{}  ({~}), defined by {~}", "{}  （{}），定义来自{}"},
    {"the command line", "命令行"},
    {"the default", "默认"},
    {"the run it is asked for in", "提出它的运行"},
    {"a preset", "预设"},
    {"a new one  ({~})", "新的一个  （{}）"},
    {"no  ({~})", "不是  （{}）"},
    {"{}  read", "{}  只读"},
    {"{}  read and written", "{}  读写"},
    {"{}  read and written: a branch of it", "{}  读写：它的分支"},
    {"{}  read and written: the run's own", "{}  读写：这次运行自己的"},
    {"{}  read: the way to luban", "{}  只读：通往 luban"},
    {"nothing else", "没有别的"},
    {"wait for a word", "等你决定"},
    {"for the task", "到任务结束"},
    {"the environment of run {n}", "运行{}的环境"},
    {"run {n}, and not within what that may", "运行{}，不受它的准许限制"},
    {"what came from outside of this system: more is asked for", "读过来自这个系统以外的内容：更多的事要先问"},
    {"{}: passed although they hold a key", "{}：带着密钥，仍然传入"},
    {"what it finds", "看它能找到什么"},
    {"all of it, this once", "这一次全部给它"},
    // ── who you are ──
    {"{}, whose system this is", "{}，这个系统的 owner"},
    {"{n} run", "{}次运行"},
    {"{n} paused", "{}次已暂停"},
    {"{n} lost", "{}次失去看管"},
    {"changes of {~} undecided", "{}的改动等你决定"},
    {"{n} question open", "{}个问题在等答复"},
    {"{n} questions open", "{}个问题在等答复"},
    {"{w} of {w} left on the disk", "磁盘共{1}，剩余{0}"},
    // ── what happened ──
    {"run {n} ({}) failed: {~}", "运行{}（{}）失败：{}"},
    {"run {n} ({}) ended", "运行{}（{}）结束了"},
    {"run {n} ({}) ended; {~}", "运行{}（{}）结束了；{}"},
    {"what it wrote last: {}", "最后的输出：{}"},
    {"what it changed waits for a decision: {}", "它的改动等你决定：{}"},
    {"what run {n} ({}) changed waits for a decision: {}", "运行{}（{}）的改动等你决定：{}"},
    {"run {n} ({}) is lost: whether a program of it is left cannot be told", "运行{}（{}）失去看管：不知道它的程序是否还在"},
    {"run {n} did not go: a program of it is left", "运行{}没有结束：还有程序留着"},
    {"run {n} did not go on from what it had saved, and sleeps again: {~}", "运行{}没能从保存的状态继续，又休眠了：{}"},
    {"run {n} could not be woken, and sleeps still: {~}", "运行{}没有唤醒，仍在休眠：{}"},
    {"question {n} waits, from {}: {}", "问题{}在等答复，来自{}：{}"},
    {"question {n} was let: {}", "问题{}已准许：{}"},
    {"question {n} was denied: {}", "问题{}已拒绝：{}"},
    {"question {n} is over, as {~}: {}", "问题{}不用答复了，{}：{}"},
    {"the run that asked has ended", "提问的运行已经结束"},
    {"the time it was let for has passed", "准许的时间已过"},
    {"there is little room left for luban's files, with {}", "留给 luban 文件的空间不多了：{}"},
    {"by nobody yet", "还没有"},
    {"by agent admin ({}), run {}", "agent admin（{}），运行{}"},
    {"by agent admin ({}), {}", "agent admin（{}），{}"},
    {"do {n} thing without a word of yours", "不用问你就可以做{}件事"},
    {"do {n} things without a word of yours", "不用问你就可以做{}件事"},
    {"all with your own runs; the rest is asked of the owner", "自己的运行可以随意处理，其他的要问 owner"},
    {"what runs {} changed", "运行{}的改动"},
    {"choose the agent that looks after this system", "选一个 agent 来照看这个系统"},
    {"what others may do here", "别人在这里可以做什么"},
    {"decide on what run {} changed", "决定运行{}的改动"},
    {"all you have not seen", "所有没看过的"},
    {"wait for what happens next", "等下一件事发生"},
    {"when it is asked for", "用到时启动"},
    {"whenever luban does", "luban 运行时就运行"},
    {"after {~} without an event", "{}没有事件之后"},
    {"after {~} with nothing in hand", "{}没有事做之后"},
    {"{n} times a day", "每天{}次"},
    {"{}, as {}: here it does nothing any more", "{}，在那边叫{}：它在这里不再做任何事"},
    {"{}, by itself, where that is not reached for {~}", "{}，如果{1}连不上这里就自己接手"},
    {"{}, when you say so there: luban agent takeover", "{}，要在那边说一声：luban agent takeover"},
    {"it does nothing here until that is reached again: by now it may go on there", "连上那边之前它在这里什么也不做：它可能已经在那边继续了"},
    {"not sent: {}", "没有送到：{}"},
    {"sent there as it was {~} ago", "送过去的是{}前的样子"},
    {"it is being sent there for the first time", "正在第一次送过去"},
    {"{}, which is told that it goes on here when it is reached", "{}，连上以后会告诉它这个 agent 在这里继续"},
    {"goes on at {}, as {}", "在{}继续，名字是{}"},
    {"{~} after it was last heard of", "最后一次收到消息的{}后"},
    {"never", "从不"},
    {"give it a program that is its body", "给它一个用来运行的程序"},
    {"not needed now", "现在用不到"},
    {"ended with {n}", "退出状态是{}"},
    {"returned {n} to {}", "对{1}返回{0}"},
    {"run as one", "以管理员身份运行"},
    // ── more of systems and images ──
    {"all that is known of it", "它的全部情况"},
    {"go into it", "进入它"},
    {"go back", "退回去"},
    {"move it", "升级它"},
    {"make it there", "在那边创建"},
    {"what would move is not known", "不知道会升级什么"},
    {"what there is is not known", "不知道有哪些"},
    {"{} to {}", "{} 到 {}"},
    {"the system {w} is not as it should be", "系统{}不正常"},
    {"is there already", "已经有了"},
    {"is there, and is yours to change", "已经有了，由你修改"},
    {"is `{}`: small letters, digits, `_` and `-`, a letter first", "是 `{}`：只用小写字母、数字、`_` 和 `-`，以字母开头"},
    {"is a person's to write", "由人来写"},
    {"is at work in {}", "正在{}里工作"},
    {"is not said, and a password is somebody's", "没有写，而密码要属于某个用户"},
    {"has a password or none", "要么有密码，要么没有"},
    {"is to have a password, and the input has none", "要设密码，但输入里没有"},
    {"holds {~} ({}) nobody can have again", "有{}（{}），删除后找不回来"},
    {"for whom this is asked is not said", "没有写明是替谁提出的"},
    {"is what was asked for, and the words say another thing", "是所要求的，但命令写的是另一件事"},
    {"carries programs from elsewhere, and there is nobody at this terminal to agree to them", "带有来自别处的程序，而终端前没有人可以同意"},
    {"carries programs from elsewhere; it is to be agreed to", "带有来自别处的程序，需要同意"},
    {"carries programs from elsewhere", "带有来自别处的程序"},
    {"it is not written whole, and nothing starts from it", "没有写完整，不能用它启动"},
    {"{} is made, and how its runs are is not written", "{}已经创建，但没有写下在它里面怎样运行"},
    {"{n} package with what they need, 1 of them is not here yet: later systems use it", "{}个包，连同它们需要的；其中 1 个这里还没有，以后的系统会共用"},
    {"{n} packages with what they need, 1 of them is not here yet: later systems use it", "{}个包，连同它们需要的；其中 1 个这里还没有，以后的系统会共用"},
    {"{n} packages with what they need, {n} of them are not here yet: later systems use them", "{}个包，连同它们需要的；其中{}个这里还没有，以后的系统会共用"},
    {"disk = true in [has], or another name for that environment", "在 [has] 里写 disk = true，或给那个环境换一个名字"},
    // ── more of others, and other nodes ──
    {"what somebody needs who is to write to you", "想给你写信的人需要什么"},
    {"have to do with other nodes", "与其他节点往来"},
    {"it lies beside the work, where whoever has that finds it", "放在工作旁边，拿到工作的人就能找到"},
    {"at {}", "在{}"},
    {"nowhere: this node goes to them", "不能连进来：由这个节点去找他们"},
    {"nowhere: {}", "不能连进来：{}"},
    {"none: what is agreed on here stays here", "没有：在这里约定的只留在这里"},
    {"{n} others known, {n} letters on their way, {n} kept for others", "认识{}个，{}封信在路上，替别人保管{}封"},
    {"{n} other known, {n} letters on their way, {n} kept for others", "认识{}个，{}封信在路上，替别人保管{}封"},
    {"{n} others known, {n} letter on their way, {n} kept for others", "认识{}个，{}封信在路上，替别人保管{}封"},
    {"{n} other known, {n} letter on their way, {n} kept for others", "认识{}个，{}封信在路上，替别人保管{}封"},
    {"that of {} is {} this one's: the two do not reach each other until the wrong one is set", "{}的时钟比这里{}：把不准的那个调好，两边才能连上"},
    {"what others write is read by a program this system does not hold to its own files", "读取别人来信的程序，这个系统限制不了它只用自己的文件"},
    {"two cards of one number are known: somebody else may have its key", "有两张名片用了同一个编号：可能有别人拿着它的密钥"},
    {"not by anything that is known here", "这里不知道"},
    {"there is no card", "没有名片"},
    {"no card of theirs is known here", "这里没有对方的名片"},
    {"it was found to be `{}`, and that was not said", "查出来是 `{}`，但没有告诉别人"},
    {"is not what came of that work, which is {}", "不是那项工作的结果，结果应是{}"},
    {"is told to nobody", "没有告诉任何人"},
    {"is no directory of this work", "不是这项工作的目录"},
    {"is no file of this work", "不是这项工作的文件"},
    {"is not what luban sends of an agent", "不是 luban 送来的 agent"},
    {"an agent of another node", "另一个节点上的 agent"},
    {"has the line you gave", "已有你给的那一行"},
    {"is the one that made this line", "就是写出这一行的节点"},
    {"has no address for a line, and there is nobody at this terminal to compare digits", "没有地址可以写进那一行，而终端前没有人比对数字"},
    {"the line that `luban node pair` shows, carried to the other", "把 `luban node pair` 显示的那一行带到对方那里"},
    {"what follows from the line", "由那一行决定"},
    {"both on one network; or at the other: luban node pair <address of this one>", "两台在同一个网络上；或者在另一台上：luban node pair <这台的地址>"},
    {"the two are one owner's, and the other may do nothing here", "两台属于同一个 owner，另一台不能在这里做任何事"},
    {"{} is reached no more", "连不上{}了"},
    {"is taken here", "在这里被占用"},
    // ── more of windows ──
    {"see the last one", "看最后一个"},
    {"press there", "点那里"},
    {"give it a file", "给它一个文件"},
    {"it is not seen", "看不到它"},
    {"{n}: half within {} ms, 99 of 100 within {} ms", "{}次：一半在{}毫秒内，99% 在{}毫秒内"},
    // ── lines that do not read ──
    {"`{}` is no number", "`{}` 不是数字"},
    {"`{}` is no time, as in 30m or 2h", "`{}` 不是时长，应该像 30m 或 2h"},
    {"`{}` is no time, as in 5m", "`{}` 不是时长，应该像 5m"},
    {"`{}` is no size, as in 128M", "`{}` 不是大小，应该像 128M"},
    {"`{}` is no number of requests", "`{}` 不是请求的次数"},
    {"`{}` is no number of a window", "`{}` 不是窗口的编号"},
    {"`{}` is no event's number", "`{}` 不是事件的编号"},
    {"`{}` is no generation's number: luban history {}", "`{}` 不是世代的编号：luban history {}"},
    {"`{}` is no question's number, and no permission's word", "`{}` 不是问题的编号，也不是准许的代号"},
    {"`{}` is no question's number: `luban may` lists them", "`{}` 不是问题的编号：用 `luban may` 列出"},
    {"`{}` is no question's number, and no grant's word: `luban may` lists them", "`{}` 不是问题的编号，也不是准许的代号：用 `luban may` 列出"},
    {"`{}` is none of a run's number, agent/<name>, service/<name>, skill/<name>, environment/<name> and question/<number>",
     "`{}` 不是运行的编号，也不是 agent/<名字>、service/<名字>、skill/<名字>、environment/<名字> 或 question/<编号>"},
    {"`{}` is none of luban's services: `luban services` lists them", "`{}` 不是 luban 的服务：用 `luban services` 列出"},
    {"`{}` is none of the shells luban completes in: {}", "luban 不支持在 `{}` 里补全；支持的有：{}"},
    {"`{}` is nothing that is done with a window: {}, choose, attach", "对窗口不能做 `{}`；可以做的有：{}、choose、attach"},
    {"`luban {} <run>`: its number, as `luban ps` lists it", "`luban {} <运行>`：编号见 `luban ps`"},
    {"`luban {} <run>`: its number, as `luban ps --all` lists it", "`luban {} <运行>`：编号见 `luban ps --all`"},
    {"`luban stop <run>`: its number, as `luban ps` lists it, or the name of a system", "`luban stop <运行>`：编号见 `luban ps`，或者写系统的名字"},
    {"`luban link move <run> <link>`: its number, as `luban link` lists it", "`luban link move <运行> <网络>`：编号见 `luban link`"},
    {"`luban forget <number>`: one lesson's, as `luban recall` lists it", "`luban forget <编号>`：编号见 `luban recall`"},
    {"`{} <number>`: one lesson's, as `luban recall` lists it", "`{} <编号>`：编号见 `luban recall`"},
    {"`--args` takes JSON, as in '{\"over\": 3600}'", "`--args` 后面是 JSON，例如 '{\"over\": 3600}'"},
    {"--systems and --desktops: without either, both are shown", "--systems 和 --desktops 只写一个；都不写就全部显示"},
    {"--mine and --theirs are two answers to one question", "--mine 和 --theirs 只能写一个"},
    {"--for and --always are two answers to one question", "--for 和 --always 只能写一个"},
    {"--failed and --disputed are two answers", "--failed 和 --disputed 只能写一个"},
    {"with --undo there is a choice of --files, --mine and --theirs", "和 --undo 一起只能用 --files、--mine 和 --theirs"},
    {"--times: how often is what --about, --effect and --why are about", "--times 要和 --about、--effect 或 --why 一起用"},
    {"--days is from 1 to 90", "--days 在 1 到 90 之间"},
    {"--one-in is a number", "--one-in 后面是数字"},
    {"--off is all there is to say with it", "写了 --off 就不用写别的"},
    {"--with is a line of JSON", "--with 后面是一行 JSON"},
    {"--with is what a criterion is given, and none is said", "--with 是给判据的条件，但没有写判据"},
    {"--matter is its name, whole, as `luban matter <matter> --json` has it", "--matter 要写完整的名字，见 `luban matter <事情> --json`"},
    {"--result: what came of it is to be said of a work that was completed", "--result：完成了的工作才写结果"},
    {"--result: what came of the work is a file you have", "--result：工作的结果是你手里的一个文件"},
    {"--checked-by: among whom is drawn who does it again", "--checked-by：从这些人里抽一个来重做"},
    {"one of --seen, --vouched and --redone is what is said of it", "要写 --seen、--vouched、--redone 中的一个"},
    {"what is said is missing", "没有写要说的话"},
    {"what is to be remembered is not said", "没有写要记住什么"},
    {"why is to be said with it", "要同时写明原因"},
    {"{} is yes or no", "{} 要写 yes 或 no"},
    {"a port of a node, and one here where it is to be another: `luban port study:3000 8080`", "写节点的端口；这里要用别的端口时再写一个：`luban port study:3000 8080`"},
    {"there is no `luban {}`", "没有 `luban {}` 这个命令"},
    // ── why ──
    {"the bus", "总线"},
    {"the manager of runs", "运行的管理"},
    {"the versions of files", "文件的版本"},
    {"the network", "网络"},
    {"the windows in memory", "内存里的窗口"},
    {"this node among others", "与其他节点的往来"},
    {"what plugins find", "插件要用的东西"},
    {"the agents", "agent"},
    {"this", "这件事"},
    {"it", "它"},
    {"the input", "输入"},
    {"the terminal", "终端"},
    {"its terminal", "它的终端"},
    {"the digits", "数字"},
    {"the work", "这项工作"},
    {"this node", "这个节点"},
    {"this program", "这个程序"},
    {"luban's directory", "luban 的目录"},
    {"luban's services", "luban 的服务"},
    {"the loader of this program", "启动这个程序的 okrun"},
    {"the way there", "去那里的路"},
    {"the person at this terminal", "终端前的人"},
    {"environment {w}", "环境{}"},
    {"service {w}", "服务{}"},
    {"skill {w}", "技能{}"},
    {"work {w}", "工作{}"},
    {"port {w}", "端口{}"},
    {"is for a person to agree to, and there is none at this terminal", "要由人同意，而终端前没有人"},
    {"is for a person to say, outside of every run", "要由人在运行之外说"},
    {"is for a person to come to, and this is asked in a run", "只有人可以进去，而这是在运行里提出的"},
    {"are for a person to compare, and there is none at this terminal", "要由人来比对，而终端前没有人"},
    {"is kept by a person, outside of every run", "由人在运行之外保管"},
    {"is asked in a run", "是在运行里提出的"},
    {"ask it outside of every run", "请在运行之外提出"},
    {"has a terminal for a person, and this is asked in a run", "的终端是给人用的，而这是在运行里提出的"},
    {"this is not at its terminal", "这里不是它的终端"},
    {"is not at a terminal itself", "自己不在终端上"},
    {"has no terminal to join: it was started at one, or nothing here makes them", "没有可以接上的终端：它是直接在终端上启动的，或者这里创建不了终端"},
    {"has ended", "已经结束"},
    {"has gone", "已经不在了"},
    {"did not end", "没有结束"},
    {"did not come", "没有来"},
    {"cannot be written", "写不进去"},
    {"cannot be come to: {}", "到不了：{}"},
    {"is not known", "没有这个"},
    {"is not known here", "这里没有这个"},
    {"is not known here: no node of yours sent it", "这里没有这个：你的节点没有送来过"},
    {"a file is not there", "有文件不存在"},
    {"a file was not written", "有文件没有写成"},
    {"is no name for an agent: small letters, digits, `-` and `_`", "不能作 agent 的名字：只用小写字母、数字、`-` 和 `_`"},
    {"is here already, and is another one", "这里已经有了，是另一个"},
    {"is being taken up already, as {}", "正在接过来，名字是{}"},
    {"has no disk, and your systems are in that Linux", "没有磁盘，而你的系统都在那个 Linux 里"},
    {"has no program: it says how something is done", "没有程序：它只写了事情怎么做"},
    {"does not know {}: a newer one does", "不认识{}：新一点的版本才认识"},
    {"names files of your owner's computer, and is not done for a run", "指的是 owner 电脑上的文件，不能替运行去做"},
    {"names no criterion: nobody can do it again", "没有写判据：没有人能重做"},
    {"this is an administrator's to do", "这要由管理员来做"},
    {"was there within five minutes, or did not say yes", "五分钟内没有人来，或者没有同意"},
    {"it is written down, and does not answer yet", "已经写下，但还没有回应"},
    // ── why, in the words of the services ──
    {"the manager", "管理服务"},
    {"answers nobody", "没有回应"},
    {"nobody answers", "没有人回应"},
    {"does not answer", "没有回应"},
    {"the link", "网络"},
    {"the link {w}", "网络{}"},
    {"the packages", "包"},
    {"the question", "提出的问题"},
    {"the program", "程序"},
    {"the package", "包"},
    {"the project", "项目"},
    {"the directory {}", "目录{}"},
    {"the desktop {w}", "桌面{}"},
    {"the user {w}", "用户{}"},
    {"the machine", "虚拟机"},
    {"a machine", "虚拟机"},
    {"a system", "系统"},
    {"a file", "文件"},
    {"a link", "链接"},
    {"a node", "节点"},
    {"a card", "名片"},
    {"a letter", "信"},
    {"the card", "名片"},
    {"the line", "那一行"},
    {"that node", "那个节点"},
    {"the owner", "owner"},
    {"the flow", "动作流"},
    {"the engine", "执行动作流的程序"},
    {"the keys", "密钥"},
    {"the keys of this home", "这里的密钥"},
    {"the window", "窗口"},
    {"window {n}", "窗口{}"},
    {"the picture", "画面"},
    {"the result", "结果"},
    {"the criterion", "判据"},
    {"its supervisor", "看管它的程序"},
    {"its end", "它的结束"},
    {"the table of runs", "运行的记录"},
    {"a look at run {n}", "查看运行{}"},
    {"line {n}", "第{}行"},
    {"is not there", "不在"},
    {"is not there any more", "已经不在了"},
    {"is not there for whoever asks", "在你这里不存在"},
    {"there are none for whoever asks", "你这里没有"},
    {"is none of yours", "不是你的"},
    {"is none of luban's", "不是 luban 的"},
    {"is not on the path", "在 PATH 里找不到"},
    {"is no file", "不是文件"},
    {"is not a directory", "不是目录"},
    {"does not read", "读不懂"},
    {"does not read: {}", "读不懂：{}"},
    {"`{}` does not read", "读不懂 `{}`"},
    {"cannot be opened", "打不开"},
    {"{} cannot be opened", "打不开{}"},
    {"{} cannot be opened: {}", "打不开{}：{}"},
    {"cannot be read", "读不了"},
    {"cannot be read: {}", "读不了：{}"},
    {"cannot be made: {}", "创建不了：{}"},
    {"cannot be made: {~}, and wrote: {}", "创建不了：{}。它最后输出：{}"},
    {"{} cannot be made: {}", "创建不了{}：{}"},
    {"{} cannot be written: {}", "写不了{}：{}"},
    {"cannot be written: {}", "写不了：{}"},
    {"cannot be started: {}", "启动不了：{}"},
    {"{} cannot be started: {}", "启动不了{}：{}"},
    {"cannot be started here: {}", "在这里启动不了：{}"},
    {"does not run here: {}", "在这里运行不了：{}"},
    {"cannot be had now: {}", "现在拿不到：{}"},
    {"cannot be had: {}", "拿不到：{}"},
    {"ended with {}", "退出状态是{}"},
    // a run
    {"is ending, and starts nothing new", "正在结束，不再启动新的"},
    {"is at work already, in run {n}", "已经在工作，在运行{}里"},
    {"sleeps, in run {n}", "在休眠，在运行{}里"},
    {"is asleep", "在休眠"},
    {"is paused", "已暂停"},
    {"is running", "在运行"},
    {"is preparing", "还在准备"},
    {"is stopping", "正在结束"},
    {"was stopped", "被结束了"},
    {"was stopped before it started", "启动前就被结束了"},
    {"was stopped meanwhile", "这期间被结束了"},
    {"was ended", "被结束了"},
    {"has somebody at its terminal", "的终端上有人"},
    {"Ctrl-\\ leaves it", "按 Ctrl-\\ 离开"},
    {"has run {n} at work in it", "里面还有运行{}"},
    {"has no supervisor that answers", "没有回应的看管程序"},
    {"its supervisor does not answer", "看管它的程序没有回应"},
    {"its supervisor does not answer, and nothing else has a hand on its programs", "看管它的程序没有回应，也没有别的能管到它的程序"},
    {"is lost: nothing here has a hand on its programs", "失去看管：这里管不到它的程序"},
    {"is prepared still: it ends as soon as that is done, and starts nothing", "还在准备：准备好就结束，不会启动程序"},
    {"cannot go on where it was: its program neither says how it is started again nor saves what it holds itself", "不能从停下的地方继续：它的程序没有写明怎样重新启动，也不保存自己的状态"},
    {"`again` in programs/{}.toml: the words it is started with to go on", "在 programs/{}.toml 里写 `again`：继续时加上的参数"},
    {"ended before it had read what was saved", "没读完保存的内容就结束了"},
    {"did not go on from what it had saved, and sleeps", "没能从保存的内容继续，仍在休眠"},
    {"is waited for where it was started, and goes with whoever waits", "启动它的地方在等它，等的一方离开它就结束"},
    {"is no less than what is left of run {n}'s: {} bytes", "不小于运行{}剩余的：{}字节"},
    {"is more than what is left of run {n}'s: {} s", "超过运行{}剩余的：{}秒"},
    {"state less, or wait for another of its runs to end", "写小一点，或等它的另一次运行结束"},
    {"has no windows in memory", "没有内存里的窗口"},
    {"windows = \"virtual\" in its environment", "在它的环境里写 windows = \"virtual\""},
    {"has no window {n}", "没有窗口{}"},
    {"has no window now", "现在没有窗口"},
    {"are where they lie: this system shows a directory at no other name than its own, and openkal's programs alone find it at another", "在原来的位置：这个系统不能让目录有别的名字，只有 openkal 的程序能按另外的名字找到"},
    {"its windows", "它的窗口"},
    {"are on a person's desktop now, and nobody else is at them", "现在显示在桌面上，由那里的人操作"},
    {"this desktop", "这个桌面"},
    {"was not reached for 5m", "已经 5 分钟连不上"},
    {"its windows did not come", "没有收到它的窗口"},
    {"has not been drawn yet", "还没有画出来"},
    {"has no files any more", "的文件已经不在了"},
    {"has no files yet", "还没有文件"},
    {"has no branch: what it changed is changed there", "没有分支：它直接改了原来的文件"},
    {"works on the original files: what it changed is changed there", "直接使用原来的文件：改动已经在那里了"},
    {"works on the files of run {n}", "使用运行{}的文件"},
    {"changed nothing", "没有改动"},
    {"had changes, which were {~}", "有过改动，{}"},
    {"taken", "已经取回"},
    {"dropped", "已经放弃"},
    {"has files run {n} still works on", "的文件还有运行{}在用"},
    {"has changes nobody has taken", "有还没取回的改动"},
    {"was taken more than {n} days ago, and what was here before is not kept any more", "取回已经超过{}天，原来的内容没有保留"},
    {"was taken, and what was here before is not kept", "已经取回，原来的内容没有保留"},
    {"was taken, and what was here before is not kept any more", "已经取回，原来的内容不再保留"},
    {"cannot be taken back: {}", "撤回不了：{}"},
    {"cannot be taken: {}", "取回不了：{}"},
    {"cannot decide about its own changes: whoever asked for it does", "不能决定自己的改动：由提出它的一方决定"},
    {"changed only what git ignores: {}", "只改动了 git 忽略的文件：{}"},
    {"was committed differently on both sides", "两边的提交不同"},
    {"git is not on the path", "在 PATH 里找不到 git"},
    {"holds `{}`, and names what is hidden, not what is shown", "里面有 `{}`：这里要写隐去的，不是写给看的"},
    {"is for a branch, and this run works on the files themselves", "只用于分支，而这次运行直接使用原来的文件"},
    {"has no secret that luban knows, and nothing is hidden there", "里面没有 luban 认得的密钥，没有隐去任何内容"},
    {"holds secrets that git has as well: those are as they are", "里面的密钥 git 里也有：那边的保持原样"},
    {"names run {n}, and there is none for whoever asks", "写的是运行{}，对提出的一方来说没有"},
    {"names run {n}, which has ended", "写的是运行{}，它已经结束"},
    {"there is no agent `{w}`, said by {}", "没有 agent `{}`，写在{}里"},
    // who may
    {"was denied: question {n}", "被拒绝了：问题{}"},
    {"needs the owner's word, and nobody was asked", "要 owner 同意，而没有问过"},
    {"needs the owner's word, and the run it comes of is over: nobody is there to have the answer", "要 owner 同意，而提出它的运行已经结束：没有人等答复"},
    {"needs the owner's word, and {n} questions of yours wait already", "要 owner 同意，而你已经有{}个问题在等"},
    {"needs the owner's word, and {n} questions wait already", "要 owner 同意，而已经有{}个问题在等"},
    {"`luban deny <number>` takes one back", "用 `luban deny <编号>` 收回一个"},
    {"`luban may` lists them", "用 `luban may` 列出"},
    {"has an effect ({}) nobody may have here", "的影响是 {}，这里不让任何人做"},
    {"has an effect ({}) no program may have here", "的影响是 {}，这里不让任何程序做"},
    {"is never let to the admin, or to what it started: `never` of [admin] in may.toml", "不让 admin 和它启动的程序做：见 may.toml 里 [admin] 的 `never`"},
    {"was given to run {n} when it was started, and ends with it", "是启动运行{}时给它的，随它结束"},
    {"is luban's own: no word takes it back, and what you write does", "是 luban 自带的：不能用命令收回，要写在文件里"},
    {"is beyond what this action flow says it does at most", "超出了这个动作流写明的范围"},
    {"is beyond what this action flow says it does at most: it is at {}", "超出了这个动作流写明的范围：它在{}"},
    {"`luban aflow --ask` has the whole flow asked about before it begins", "用 `luban aflow --ask` 在开始前把整个动作流问一次"},
    {"is asked for beyond the {n} requests of this flow", "超出了这个动作流的{}个请求"},
    {"is the owner's own, and not for a flow", "只能由 owner 做，不能在动作流里提出"},
    {"is not asked for in a flow", "不能在动作流里提出"},
    {"is for somebody at a terminal", "要由人在终端前做"},
    // the network and devices
    {"is not a host run {n} may reach", "不是运行{}可以连接的主机"},
    {"is a person's own to use", "由人自己使用"},
    {"is not a device run {n} has", "不是运行{}可以使用的设备"},
    {"name it in the environment's `devices`", "在环境的 `devices` 里写上它"},
    {"is no device luban gives", "不是 luban 能给的设备"},
    {"needs a provider of it, {}, which is not here", "要靠 {}，这里没有"},
    {"is on no link", "没有连着网络"},
    {"is on no link now", "现在没有连着网络"},
    {"nobody listens there", "那里没有程序在监听"},
    {"has its program already", "已经有程序了"},
    // systems
    {"has no generation {n}", "没有第{}代"},
    {"has no generation in effect", "没有正在使用的世代"},
    {"has no generation before the one in effect", "没有比现在更早的世代"},
    {"generation {n} of {}", "{1}的第{0}代"},
    {"is the one in effect", "就是正在使用的"},
    {"is being made or changed by another luban", "正由另一个 luban 创建或修改"},
    {"wait for that", "等它做完"},
    {"is no name of a system", "不能作系统的名字"},
    {"letters, digits, `.`, `_` and `-`, a letter first", "只用字母、数字、`.`、`_` 和 `-`，以字母开头"},
    {"means something else where a system is named", "写在系统名字的位置上时有别的意思"},
    {"is in no index there is here", "在这里的索引里找不到"},
    {"needs {}, which this luban does not know", "需要{}，这个版本的 luban 不认识"},
    {"is not luban's own, and nobody has agreed to it yet", "不是 luban 自己的，还没有人同意"},
    {"luban new {} --dry-run shows it", "用 luban new {} --dry-run 查看"},
    {"does not work once it is upgraded, and is as it was: generation {n}", "升级后不能正常工作，已经退回第{}代"},
    {"could not be removed whole", "没有删除干净"},
    {"of a system are changed by a run that is in it", "由在系统里面的运行来改"},
    {"of the system {} are changed for good, and what this run changes goes with it", "系统{}的包改了就会留下，而这次运行的改动会随它消失"},
    {"is changed by whoever is in no run themselves", "由不在运行里的人来改"},
    {"is not installed", "没有安装"},
    {"is not the name of a package", "不是包的名字"},
    {"is no system that was exported", "不是导出的系统"},
    {"was written by a newer luban", "是新一点的 luban 写的"},
    {"has too little room for what is in it", "空间不够放下里面的内容"},
    {"{} MB are free", "剩余{} MB"},
    {"is there, and stays as it is", "已经有了，保持原样"},
    {"is no drive of this computer", "不是这台电脑的硬盘"},
    {"is a part of a drive, and the whole drive is written", "是硬盘的一个分区，而要写的是整块硬盘"},
    {"is in use: {} {}", "正在使用：{} {}"},
    {"cannot be written: it is protected", "写不了：有写保护"},
    {"cannot be written: is there room?", "写不了：空间够吗？"},
    {"mvm did not start", "mvm 没有启动"},
    {"needs mvm, which is not here", "需要 mvm，这里没有"},
    {"has no Linux kernel here", "这里没有 Linux 内核"},
    {"the machine has ended", "虚拟机已经结束"},
    // others
    {"has to do with no others", "没有与其他节点往来"},
    {"is over: it is good for five minutes", "过期了：五分钟内有效"},
    {"is not good: {}", "无效：{}"},
    {"may be more than one", "可能不止一个"},
    {"say more of its name", "把名字写长一点"},
    {"is none of the owner's nodes", "不是 owner 的节点"},
    {"is none of the owner's other nodes", "不是 owner 的其他节点"},
    {"is not to be reached: {}", "连不上：{}"},
    {"has another time than this node, and neither lets the other in", "的时钟与这个节点不同，互相不让对方进来"},
    {"lets nobody do anything there from another node", "不让别的节点在那里做任何事"},
    {"is this computer: nothing is outside of it", "就是这台计算机，外面没有别的"},
    {"without `luban host --`", "去掉 `luban host --`"},
    {"nothing holds this run: it is on the host", "没有东西限制这次运行，它就在 host 上"},
    {"this is asked there, outside of every run", "现在就在 host 上，不在任何运行里"},
    {"nothing was copied", "没有复制"},
    {"nothing was opened", "没有打开"},
    {"the host is not known", "查不到 host 的情况"},
    {"what is copied is not known", "读不到剪贴板"},
    {"what is let", "允许的范围"},
    {"whoever may run commands there is held by nothing: one of them can change what is let here, and what luban keeps", "能在 host 上执行命令，就等于没有限制：一条命令可以改掉这里的设置和 luban 保存的数据"},
    {"is not let here: `{}`, said by {}", "在这里不允许：`{}`，由{}决定"},
    {"is let for {} alone, by {}", "只允许 {}，由{}决定"},
    {"starts something on the host, which is not let here: `{}`, said by {}", "会在 host 上启动程序，这里不允许：`{}`，由{}决定"},
    {"is not on the path of the host", "在 host 的 PATH 里找不到"},
    {"is there for run {n} alone", "只有第 {} 次运行里才有"},
    {"is for a run that is held to what it is given, and nothing holds one in `{}`: it is on the host", "只用于受限的运行；`{}` 里的运行不受限，本来就在 host 上"},
    {"is said in a file that was brought, and whoever is within could write that", "写在带来的文件里，而里面的程序可以改那个文件"},
    {"may start any program that is here for it, and is not opened for a run", "可能启动这里的任何程序，不替运行打开"},
    {"may be a program for this system, and is not opened for a run", "对这个系统来说可能是程序，不替运行打开"},
    {"is a directory that a system may take for a program", "是目录，但有的系统会把它当成程序"},
    {"has signs a link has not", "含有链接里不会有的字符"},
    {"are said by the owner alone, whose key is at another node", "只能由 owner 来定，而 owner 的密钥在另一个节点"},
    {"is for the owner to have from another node", "只有 owner 能从别的节点使用"},
    {"is for the owner, or for an agent itself: a program it started asks nothing there", "只供 owner 或 agent 自己使用，它启动的程序不行"},
    {"its own admin alone, and not that of {}", "只由自己的 admin 照看，{} 的不管"},
    {"its admin, as the owner's others are", "这个节点的 admin，其余节点也由它照看"},
    {"its admin, and that of {}", "自己的 admin 和 {} 的 admin"},
    {"{}, another node of its owner", "{}，同一个 owner 的另一个节点"},
    {"there: luban node set --lets domain", "在那边：luban node set --lets domain"},
    {"is of an owner with other nodes already", "所属的 owner 已经有别的节点"},
    // what is written
    {"is not a word", "不是一个词"},
    {"is not a list of words", "不是一组词"},
    {"is not true or false", "不是 true 或 false"},
    {"is not a number", "不是数字"},
    {"is not a number of bytes, as in 512M or 8G", "不是大小，应该像 512M 或 8G"},
    {"is not a time, as in 30m or 2h", "不是时长，应该像 30m 或 2h"},
    {"is not a table", "不是一张表"},
    {"is not a list of tables", "不是一组表"},
    {"`{}` is no size, as in 512M or 8G", "`{}` 不是大小，应该像 512M 或 8G"},
    {"is `{}`, which is no name", "是 `{}`，不能作名字"},
    {"is `{}`, which is no time", "是 `{}`，不是时长"},
    {"is `{}`, which is no environment to begin with", "是 `{}`，不是可以作起点的环境"},
    {"has no option `{}`", "没有选项 `{}`"},
    {"the system lets no program of luban's hold another off from: {}", "系统不让 luban 的程序把别的程序挡在这些之外：{}"},
    {"unit", "归属："},
    {"a program that makes itself a background service leaves the unit: who is in it may be incomplete, and ending it may leave such a program running",
     "把自己变成后台服务的程序会离开这次运行：看到的程序可能不全，结束运行时这样的程序可能还在"},
};

// What stands by itself: the name of a column, or of what is told of one thing, and a word luban has for how something stands. In a sentence
// none of them is looked for.
constexpr i18n::Entry kNames[] = {
    {"command", "命令"},     {"state", "状态"},       {"in", "环境"},            {"directory", "目录"},     {"who", "执行者"},        {"program", "程序"},        {"held by", "限制方式"},
    {"through", "经由"},     {"asked for by", "提出者"}, {"may", "准许"},        {"branch of", "分支来自"}, {"with marks in", "密钥已隐去的文件"}, {"on the files of", "使用谁的文件"},
    {"changes", "改动"},     {"output", "输出"},      {"memory", "内存"},        {"processor", "处理器"},   {"programs", "程序"},     {"system", "系统"},         {"is", "说明"},
    {"made from", "由什么构成"}, {"generation", "世代"}, {"systems", "系统"},    {"makes systems", "能否创建系统"}, {"does at most", "最多做"}, {"requests", "请求"},
    {"args", "参数"},        {"until", "期限"},       {"run", "运行"},
    {"you are", "你是"},     {"looked after", "照看者"}, {"others may", "别人可以"}, {"happened", "发生过"},   {"agent", "agent"},         {"called", "叫作"},
    {"runs", "怎样运行"},    {"home", "它的目录"},    {"written in", "写在"},    {"looks around", "多久看一看"}, {"at most", "最多"},     {"sleeps", "何时休眠"},     {"goes on at", "接手的节点"},
    {"was sent to", "送去过"}, {"service", "服务"},   {"answers at", "应答地址"}, {"log", "日志"},           {"starts in", "启动目录"}, {"files", "文件"},          {"finds", "能找到"},
    {"network", "网络"},     {"stays", "保留多久"},   {"home begins with", "带入的设置"}, {"variables", "变量"}, {"goes on with", "继续时加上"}, {"beside", "并列于"},     {"as", "身份"},
    {"has read", "读过"},    {"action flow", "动作流"}, {"marks for secrets in", "隐去密钥的文件"}, {"purpose", "用途"}, {"for", "用途"},     {"takes at most", "最多用时"}, {"matter", "事情"},         {"asked of", "请的是"},
    {"by", "来自"},          {"stands", "情况"},      {"about", "关于"},         {"name", "名字"},          {"note", "备注"},         {"made known by", "由谁介绍"}, {"says of itself", "自称"},
    {"answered for by", "由谁担保"}, {"others come in", "别人怎样连进来"}, {"keeps letters for", "替谁保管信"}, {"joins to one another", "替谁转接"}, {"lets do here what you may", "谁可以在这里做你能做的"}, {"looked after by", "由谁照看"}, {"primary", "首选节点"}, {"asked from", "来自"}, {"the host", "host"}, {"of it is let", "允许使用"}, {"of the host", "可用 host 的"}, {"let", "允许"}, {"asked for the first time", "第一次要问"}, {"refused", "不允许"},
    {"tell its person something", "向人发通知"}, {"open links and files there", "打开链接和文件"}, {"read and replace what is copied there", "读写剪贴板"}, {"reach what listens there", "连接本机端口"}, {"run commands there", "执行命令"},
    {"now", "现在"},         {"others", "其他节点"},  {"node", "节点"},          {"owner", "owner"},        {"is in", "在哪里"},        {"is reached", "怎样连上"},
    {"waits for", "在等"},   {"for how long", "多久"}, {"may do", "可以做"},     {"last used", "上次使用"}, {"new here", "这里新增"}, {"would move", "会升级"},   {"moved", "已升级"},
    {"stay as they are", "保持原样"}, {"woken by", "由什么唤醒"}, {"keys", "密钥"}, {"what", "内容"},     {"when", "时间"},         {"not needed", "没有用到"}, {"fails", "出错"},
    {"preparing", "准备中"}, {"running", "运行中"},   {"paused", "已暂停"},      {"asleep", "休眠"},        {"stopping", "正在结束"}, {"ended", "已结束"},        {"lost", "失去看管"},
    {"taken", "已取回"},     {"dropped", "已放弃"},   {"yes", "能"},             {"none", "没有"},          {"in effect", "正在使用"}, {"kept", "保留着"},        {"done", "已完成"},
    {"ABOUT", "关于"},       {"ADDRESS", "地址"},     {"AGENT", "AGENT"},       {"AT NODE", "所在节点"},   {"BY", "依据"},           {"BY ITSELF", "自动接手"},  {"CALLED", "叫作"},
    {"COMMAND", "命令"},     {"COMPUTERNAME", "电脑名"}, {"ENVIRONMENT", "环境"}, {"EVENT", "事件"},         {"FILE", "文件"},         {"FOR", "时长"},            {"FOR HOW LONG", "多久"},
    {"FROM", "来自"},        {"GENERATION", "世代"},  {"IN", "环境"},            {"IS", "说明"},            {"LAST USED", "上次使用"}, {"LINK", "网络"},           {"MADE", "创建于"},
    {"MADE FOR", "为了"},    {"MATTER", "事情"},      {"MATTERS", "事情"},       {"MAY", "可以做"},         {"MEMORY", "内存"},       {"NAME", "名字"},           {"NOTE", "备注"},
    {"NOW", "现在"},         {"NUMBER", "编号"},      {"OUTCOME", "结果"},       {"PACKAGES", "包"},        {"PERMISSION", "代号"},   {"PICTURES", "画面"},       {"PROGRAM", "程序"},
    {"PROGRAMS", "程序"},    {"RECORD", "履历"},      {"RUN", "运行"},           {"SERVICE", "服务"},       {"SIZE", "大小"},         {"SKILL", "技能"},          {"STANDS", "情况"},
    {"STARTED AGAIN", "重启次数"}, {"STARTED BY", "由谁启动"}, {"STATE", "状态"}, {"SYSTEM", "系统"},      {"TERM", "词"},           {"TIMES", "次数"},          {"TITLE", "标题"},
    {"UNTIL", "期限"},       {"VERSION", "版本"},     {"WHAT", "内容"},          {"WHEN", "时间"},          {"WHO", "执行者"},        {"WHOSE", "谁的"},          {"WHY", "原因"},
    {"WINDOW", "窗口"},      {"WITH", "与谁"},        {"WITHOUT ASKING", "不用问"}, {"WORDS", "话"},        {"WORK", "工作"},         {"WRITTEN", "写于"},
    {"FOR WHAT", "用途"},    {"WHEN TO USE", "何时用"},
    {"{n} file", "{}个文件"},  {"{n} files", "{}个文件"}, {"{n} package", "{}个包"},  {"{n} packages", "{}个包"}, {"{n} commit", "{}个提交"}, {"{n} commits", "{}个提交"},
    {"{n}s", "{}秒"},         {"{n}m", "{}分钟"},       {"{n}h", "{}小时"},         {"{n}d", "{}天"},           {"{~} ago", "{}前"},
};

struct Form {
    std::vector<std::string_view> pieces;    // of the English, what stands between the places
    std::string                   places;    // what stands in each: `~`, `n`, `w`, or a space where it is as it is
    std::string_view              to;
    std::size_t                   says { 0 };    // how much of it is its own
};

bool is_form(std::string_view key) { return std::ranges::any_of(std::array{"{}", "{~}", "{n}", "{w}"}, [&](std::string_view place) { return key.contains(place); }); }

const std::vector<Form>& forms() {
    static const auto all = [] {
        std::vector<Form> out;
        for (const std::span<const i18n::Entry> table : {std::span<const i18n::Entry>{kAnswers}, std::span<const i18n::Entry>{kNames}})
            for (const auto& [key, text] : table) {
                if (!is_form(key)) continue;
                Form one {.to = text};
                for (auto rest = key;;) {
                    const auto open = rest.find('{');
                    one.pieces.push_back(rest.substr(0, open));
                    one.says += one.pieces.back().size();
                    if (open == rest.npos) break;
                    const auto close = rest.find('}', open);
                    one.places += close == open + 2 ? rest[open + 1] : ' ';
                    rest.remove_prefix(close + 1);
                }
                out.push_back(std::move(one));
            }
        std::ranges::stable_sort(out, std::ranges::greater{}, &Form::says);
        return out;
    }();
    return all;
}
const std::map<std::string_view, std::string_view>& whole() {
    static const auto all = [] {
        std::map<std::string_view, std::string_view> out;
        for (const auto& [key, text] : kAnswers) if (!is_form(key)) out.emplace(key, text);
        return out;
    }();
    return all;
}

// What stands in the places of a form; nothing where the text has another one.
std::optional<std::vector<std::string_view>> places_in(const Form& form, std::string_view text) {
    if (!text.starts_with(form.pieces.front())) return std::nullopt;
    text.remove_prefix(form.pieces.front().size());
    std::vector<std::string_view> out;
    for (const auto piece : form.pieces | std::views::drop(1) | std::views::take(form.pieces.size() - 2)) {
        const auto at = text.find(piece);
        if (at == text.npos) return std::nullopt;
        out.push_back(text.substr(0, at));
        text.remove_prefix(at + piece.size());
    }
    if (!text.ends_with(form.pieces.back())) return std::nullopt;
    out.push_back(text.substr(0, text.size() - form.pieces.back().size()));
    for (const auto& [place, kind] : std::views::zip(out, form.places))
        if (place.empty() || (kind == 'n' && !std::ranges::all_of(place, [](char c) { return c >= '0' && c <= '9'; })) || (kind == 'w' && place.contains(' '))) return std::nullopt;
    return out;
}

// A letter of Chinese, and not one of its marks, which keep their own distance.
bool is_letter(std::string_view text, bool last) {
    if (text.empty()) return false;
    std::size_t at = 0;
    if (last)
        for (at = text.size() - 1; at > 0 && (static_cast<unsigned char>(text[at]) & 0xc0) == 0x80;) --at;
    const auto byte = [&](std::size_t i) { return at + i < text.size() ? static_cast<unsigned char>(text[at + i]) : 0u; };
    const auto code = byte(0) >= 0xe0 && byte(0) < 0xf0 ? (byte(0) & 0x0fu) << 12 | (byte(1) & 0x3fu) << 6 | (byte(2) & 0x3fu) : 0u;
    return code >= 0x4e00 && code <= 0x9fff;
}
bool is_typed(char c) { return c > ' ' && c < 0x7f && !std::string_view{",.;:!?)]}"}.contains(c); }

void put_beside(std::string& out, std::string_view more) {
    if (more.empty()) return;
    if (!out.empty() && ((is_letter(out, true) && is_typed(more.front())) || (static_cast<unsigned char>(out.back()) > ' ' && static_cast<unsigned char>(out.back()) < 0x7f && !std::string_view{"([{+-"}.contains(out.back()) && is_letter(more, false)))) out += ' ';
    out += more;
}

std::string said(std::string_view text, int depth);

std::string filled(const Form& form, const std::vector<std::string_view>& places, int depth) {
    std::string out;
    std::size_t next = 0;
    for (std::size_t at = 0; at < form.to.size();) {
        const auto open = form.to.find('{', at);
        put_beside(out, form.to.substr(at, open == form.to.npos ? open : open - at));
        if (open == form.to.npos) break;
        const auto close = form.to.find('}', open);
        const auto which = form.to.substr(open + 1, close - open - 1);
        const auto place = which.empty() ? next++ : static_cast<std::size_t>(which.front() - '0');
        if (place < places.size()) put_beside(out, form.places[place] == '~' ? said(places[place], depth + 1) : std::string{places[place]});
        at = close + 1;
    }
    return out;
}

std::string said(std::string_view text, int depth) {
    if (const auto it = whole().find(text); it != whole().end()) return std::string{it->second};
    if (depth > 6) return std::string{text};
    // How long ago it was stands after what was.
    if (const auto when = text.rfind(" ("); when != text.npos && when != 0 && text.ends_with(" ago)"))
        return std::format("{}（{}）", said(text.substr(0, when), depth + 1), said(text.substr(when + 2, text.size() - when - 3), depth + 1));
    for (const auto& form : forms())
        if (const auto places = places_in(form, text)) return filled(form, *places, depth);
    // Two things that are said in one line, each by its own form.
    for (const auto& [english, chinese] : {std::pair<std::string_view, std::string_view>{"; ", "；"}, {": ", "："}})
        if (const auto at = text.find(english); at != text.npos && at != 0) {
            const auto one = text.substr(0, at), other = text.substr(at + english.size());
            auto first = said(one, depth + 1), then = said(other, depth + 1);
            if (first != one || then != other) return std::format("{}{}{}", first, first != one && then != other ? chinese : english, then);
        }
    // A list, where each of its parts is known.
    if (text.contains(", ")) {
        std::string out;
        for (const auto part : text | std::views::split(std::string_view{", "})) {
            const std::string_view one {part};
            const auto theirs = said(one, depth + 1);
            if (theirs == one) return std::string{text};
            out += (out.empty() ? "" : "，") + theirs;
        }
        return out;
    }
    return std::string{text};
}

}  // namespace

std::string in_chinese(std::string_view text) {
    std::string out;
    // What was written with a line for each is said so.
    if (whole().contains(text) || !text.contains('\n')) return said(text, 0);
    if (auto all = said(text, 0); all != text) return all;
    for (const auto line : text | std::views::split('\n')) out += (out.empty() ? "" : "\n") + said(std::string_view{line}, 0);
    return out;
}

std::string name_in_chinese(std::string_view text) {
    const auto it = std::ranges::find(kNames, text, &i18n::Entry::key);
    return it != std::ranges::end(kNames) ? std::string{it->text} : in_chinese(text);
}

std::string in_chinese(std::string_view where, std::string_view what) {
    const auto both = std::format("{} {}", where, what);
    if (auto said = in_chinese(both); said != both) return said;
    auto out = in_chinese(where);
    const auto of_it = in_chinese(what);
    if (is_letter(out, true) && is_letter(of_it, false)) return out + of_it;
    put_beside(out += is_letter(out, true) || is_letter(of_it, false) ? "" : " ", of_it);
    return out;
}

std::span<const i18n::Entry> answers_in_chinese() {
    static const auto all = [] {
        std::vector<i18n::Entry> out {std::from_range, kAnswers};
        out.append_range(kNames);
        return out;
    }();
    return all;
}

}  // namespace luban
