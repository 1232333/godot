# 中文脚本 (ZhScript)

用中文关键字写 GDScript。`.zs` 文件在编辑器里保存时自动编译成同名 `.gd`，
引擎实际运行的是生成的 `.gd`，所以**所有平台（包括安卓）和导出后的游戏都能直接用**。

- 在编辑器里新建 `角色.zs`（它会像文本文件一样在脚本编辑器里打开），保存即生成 `角色.gd`。
- 把生成的 `角色.gd` 挂到节点上。**不要手改 `.gd`**，它会被覆盖。
- 菜单「项目 → 工具 → 编译全部中文脚本」可一次编译整个项目。
- 行号一一对应：GDScript 报错的行号就是 `.zs` 里的行号。
- 若同名 `.gd` 是手写的（没有文件末尾的生成标记），插件会拒绝覆盖并报错。

```
继承 节点2D

导出 变量 速度：浮点 = 200.0

函数 准备好()：
	打印(“你好，世界”)

函数 每帧(增量：浮点)：
	如果 速度 > 0：
		position.x += 速度 * 增量
```

## 规则

- 关键字必须是**独立的词**（前后是空格或标点）。`当前血量`、`是否死亡` 这类名字不会被误改。
- 字符串和注释原样保留，不翻译。
- 全角标点（`：，（）＝＋` 等）、全角字母数字、中文引号 `“ ”` `‘ ’` 会自动换成半角。
- 缩进可以用 Tab、空格或全角空格（全角空格会变成 Tab）。
- 中文变量名/函数名原样保留。GDScript 的 Unicode 标识符需要文本服务器支持；官方安卓模板默认带的高级文本服务器支持。
- 三引号字符串里的内容不翻译。

## 词表

| 中文 | GDScript | 中文 | GDScript |
|---|---|---|---|
| 函数 | func | 变量 | var |
| 静态 | static | 常量 | const |
| 如果 / 否则如果 / 否则 | if / elif / else | 继承 | extends |
| 当 | while | 类名 | class_name |
| 对于 … 在 … | for … in … | 内部类 | class |
| 返回 / 跳出 / 继续 / 通过 | return / break / continue / pass | 信号 | signal |
| 匹配 | match | 枚举 | enum |
| 并且 / 或者 / 非 | and / or / not | 断言 / 等待 / 预加载 | assert / await / preload |
| 是 / 作为 | is / as | 自身 / 父类 | self / super |
| 真 / 假 / 空 | true / false / null | 导出 | @export |
| 导出范围 / 导出枚举 | @export_range / @export_enum | 就绪时 | @onready |
| 工具 | @tool | | |

类型：整数 int，浮点 float，字符串 String，布尔 bool，数组 Array，字典 Dictionary，
无返回值 void，向量2 Vector2，向量3 Vector3，颜色 Color，节点 Node，节点2D Node2D，节点3D Node3D。

内置函数：打印 print，范围 range，长度 len，绝对值 abs，最大值 max，最小值 min，限制 clamp，
转字符串 str，转整数 int，转浮点 float，随机浮点 randf，随机整数 randi。

生命周期名（仅出现在 `函数` 之后才会被翻译）：
初始化 `_init`，准备好 `_ready`，每帧 `_process`，物理帧 `_physics_process`，输入 `_input`，
未处理输入 `_unhandled_input`，进入树 `_enter_tree`，退出树 `_exit_tree`，绘制 `_draw`。

其他没有列出的 Godot 方法和类（`get_node`、`Sprite2D` 等）直接用英文原名。

## 测试

转换核心不依赖引擎，可以单独编译测试：

```
cd modules/zhscript/tests
g++ -std=c++17 -I.. zhscript_host_test.cpp ../zhscript_transpiler.cpp -o /tmp/zh_test && /tmp/zh_test
```
