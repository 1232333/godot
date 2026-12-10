// Standalone test for the transpiler core (no engine needed):
//   g++ -std=c++17 -I.. zhscript_host_test.cpp ../zhscript_transpiler.cpp -o /tmp/zh_test && /tmp/zh_test
#include <cstdio>
#include <string>
#include "zhscript_transpiler.h"

static int failures = 0, checks = 0;
static std::string body(const std::string &s) { // drop the trailing marker line
	std::string m = std::string(zhscript::GENERATED_MARKER) + "\n";
	if (s.size() >= m.size() && s.compare(s.size() - m.size(), m.size(), m) == 0) return s.substr(0, s.size() - m.size());
	return s;
}
static void expect(const char *name, const std::string &src, const std::string &want) {
	checks++;
	auto r = zhscript::transpile(src);
	std::string got = body(r.code);
	if (got != want) {
		failures++;
		std::printf("FAIL %s\n--- want\n%s\n--- got\n%s\n", name, want.c_str(), got.c_str());
	}
}

int main() {
	expect("basic func/if/else",
		"继承 节点2D\n函数 准备好():\n\t如果 真：\n\t\t打印(\"你好\")\n\t否则：\n\t\t通过\n",
		"extends Node2D\nfunc _ready():\n\tif true:\n\t\tprint(\"你好\")\n\telse:\n\t\tpass\n");
	expect("elif + while + for",
		"函数 测试(n：整数) → 无返回值：\n\t当 n > 0：\n\t\tn -= 1\n\t对于 i 在 范围(3)：\n\t\t继续\n\t如果 n == 1：\n\t\t返回\n\t否则如果 n == 2：\n\t\t跳出\n",
		"func 测试(n:int) -> void:\n\twhile n > 0:\n\t\tn -= 1\n\tfor i in range(3):\n\t\tcontinue\n\tif n == 1:\n\t\treturn\n\telif n == 2:\n\t\tbreak\n");
	expect("fullwidth punct, ops, digits",
		"变量 ｘ＝（１＋２）＊３；\n",
		"var x=(1+2)*3;\n");
	expect("curly quotes become ascii quotes",
		"打印(“你好，世界”)\n打印(‘a’)\n",
		"print(\"你好，世界\")\nprint('a')\n");
	expect("strings are not translated",
		"打印(\"如果 真：\")\n",
		"print(\"如果 真：\")\n");
	expect("escape inside string",
		"打印(\"a\\\"如果\")\n",
		"print(\"a\\\"如果\")\n");
	expect("comments are kept verbatim",
		"变量 a = 1 # 如果 真：\n＃ 全角注释 如果\n",
		"var a = 1 # 如果 真：\n# 全角注释 如果\n");
	expect("identifiers containing keyword text are untouched",
		"变量 当前血量 = 100\n变量 是否死亡 = 假\n",
		"var 当前血量 = 100\nvar 是否死亡 = false\n");
	expect("lifecycle names only after 函数",
		"变量 输入 = 1\n函数 输入(事件)：\n\t通过\n",
		"var 输入 = 1\nfunc _input(事件):\n\tpass\n");
	expect("annotations",
		"导出 变量 速度：浮点 = 2.5\n就绪时 变量 精灵 = $Sprite2D\n工具\n",
		"@export var 速度:float = 2.5\n@onready var 精灵 = $Sprite2D\n@tool\n");
	expect("ideographic-space indentation becomes tabs",
		"函数 f():\n\u3000\u3000返回 1\n",
		"func f():\n\t\treturn 1\n");
	expect("triple-quoted blocks copied verbatim",
		"变量 s = \"\"\"\n如果 真：\n\"\"\"\n返回\n",
		"var s = \"\"\"\n如果 真：\n\"\"\"\nreturn\n");
	expect("CRLF and BOM",
		"\xEF\xBB\xBF函数 f():\r\n\t通过\r\n",
		"func f():\n\tpass\n");
	expect("lines map 1:1",
		"\n\n函数 f():\n\n\t通过\n",
		"\n\nfunc f():\n\n\tpass\n");
	expect("match and signal",
		"信号 受伤(量：整数)\n匹配 x：\n\t1：\n\t\t通过\n",
		"signal 受伤(量:int)\nmatch x:\n\t1:\n\t\tpass\n");

	// Warnings
	checks++;
	auto w = zhscript::transpile("打印(\"没有结束\n");
	if (w.warnings.empty()) { failures++; std::printf("FAIL: unterminated string should warn\n"); }
	// Marker present exactly once and last
	checks++;
	auto r = zhscript::transpile("通过\n");
	std::string m = std::string(zhscript::GENERATED_MARKER) + "\n";
	if (r.code.find(m) != r.code.size() - m.size()) { failures++; std::printf("FAIL: marker position\n"); }

	std::printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
