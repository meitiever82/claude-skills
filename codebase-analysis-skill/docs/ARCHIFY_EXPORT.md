# Archify Export — Diagram Handoff (可选收尾)

分析产出的是**带证据的文字**;当用户还想要一张**给人看的架构图**时,把分析结果综合成
一份 **archify 架构 spec(JSON)**,再交给 archify 渲染成交互式 HTML。这是**轻量交接**,
不是把两个技能合并:codebase-analysis 负责"看懂 + 留证",archify 负责"出图"。

> 该阶段**可选**。archify 未安装时仍会写出 spec 并提示安装,不阻断分析主流程。

## 1. 定位 archify(不硬依赖)

按顺序探测,找不到就跳到"未安装"分支:

```bash
for p in "$HOME/.claude/skills/archify" "./.claude/skills/archify" "$HOME/.agents/skills/archify"; do
  [ -f "$p/bin/archify.mjs" ] && echo "ARCHIFY=$p" && break
done
```

找到后,**以 archify 自带的 schema/示例为准**(避免字段漂移):读
`$ARCHIFY/schemas/architecture.schema.json`、`$ARCHIFY/schemas/common.schema.json` 和一份
`$ARCHIFY/examples/*.architecture.json` 确认字段形状,再按下方映射填。

## 2. 映射:分析结果 → archify architecture spec

只放**有代码证据**的模块与关系(沿用主技能的 `[VERIFY:]` 纪律;无证据不进图)。

| 分析里的东西 | archify 里的表达 |
|---|---|
| 一个模块/子系统/线程 | 一个 `component`(见类型选择) |
| 入口 / ROS 节点 / API 层 | `type: frontend` |
| 核心算法/服务/处理器 | `type: backend`(主节点可不设 variant,靠连线 emphasis 强调) |
| 存储 / 数据库 / 地图 | `type: database` |
| 第三方库 / 传感器 / 外部系统 | `type: external` |
| 消息总线 / 话题 / 队列 | `type: messagebus` |
| 数据流 / 调用关系 | 一条 `connection`,`label` 用语义(协议/动作/同步异步/跨界机制) |
| 可选 / 插件 / 旁路 | 连线 `variant: "dashed"` |
| 主数据通路 | 连线 `variant: "emphasis"` |

**作者约束(来自 archify)**:一条清晰主路径;主节点 ≤ 12 个;先用自动路由,别一上来手写
坐标;组件对象**没有** `variant` 字段(强调靠连线)。把关键结论浓缩进 1–2 张 `cards`。

## 3. 保存位置

写到分析产物目录下,便于溯源:

```
<analysis-output>/diagrams/<project>.architecture.json
```

## 4. 校验 + 出图(archify 已安装)

archify 用确定性校验守住几何/构图;先 validate 迭代到 0 诊断,再 deliver:

```bash
node "$ARCHIFY/bin/archify.mjs" validate architecture <spec>.json --quality showcase --json
node "$ARCHIFY/bin/archify.mjs" deliver  architecture <spec>.json <out>.html --quality showcase --json
```

校验失败时**只改被诊断指向的对象**(`subject`),按 `supportedFixes` 修,重跑;不要整图重写。
一次通过后成品是自包含 HTML,浏览器打开可切主题、导出 PNG/SVG。

## 5. 若 archify 未安装(优雅降级)

仍然写出 `<project>.architecture.json`,并告诉用户:

> 已生成 archify 架构 spec:`diagrams/<project>.architecture.json`。
> 安装 archify 后即可渲染成交互式 HTML 图:
> `ln -s <archify-repo> ~/.claude/skills/archify`,然后
> `node ~/.claude/skills/archify/bin/archify.mjs deliver architecture <spec> <out>.html --quality showcase`

不要假装已经出图;spec 是可交付物,渲染是下一步。

## 6. 证据纪律

- spec 里每个 component/connection 都应对应分析中已 `[VERIFY:]` 过的真实模块/关系;
- 不确定的关系不画,或用 `dashed` 并在 `cards` 里注明"待确认";
- 图是分析的**投影**,不得引入分析中没有、代码里也没证据的新事实。

## 最小示例

见 [`templates/archify_architecture.json`](../templates/archify_architecture.json):只用来参考
字段形状(`meta` / `components` / `connections` / `cards`),**不要照抄其中的事实**。
