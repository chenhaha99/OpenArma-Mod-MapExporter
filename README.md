<div align="center">

# OpenArma Mod MapExporter

**Arma Reforger Workbench 地图数据导出工具**

[OpenArma 主仓库](https://github.com/chenhaha99/OpenArma) | [Main Mod](https://github.com/chenhaha99/OpenArma-Mod-Main) | [MapScanner](https://github.com/chenhaha99/OpenArma-Mod-MapScanner)

</div>

---

## 简介

OpenArma Mod MapExporter 是一个 Arma Reforger **Workbench World Editor 插件**，用于批量导出地图数据。导出的 JSON 数据可直接导入 OpenArma 后端，为 AI 指挥官提供地形感知能力。

与 [MapScanner](https://github.com/chenhaha99/OpenArma-Mod-MapScanner)（游戏内运行）不同，MapExporter 在 **Workbench 编辑器** 中运行，可以访问完整的世界数据，导出更全面的信息。

## 导出内容

| 数据类型 | 说明 |
|:---|:---|
| 实体 (Entities) | 建筑、树木、植被、军事设施等，含位置/类型/边界 |
| 地形高度 (Terrain) | 按网格采样的高度图数据 |
| 水体 (Water) | 水面高度网格数据 |
| 道路 (Roads) | 道路路径点、类型、宽度 |
| 地标 (Landmarks) | 城镇、机场、军事基地等 POI |
| 世界元数据 | 地图名称、尺寸、边界 |

## 使用方法

1. 在 Arma Reforger Workbench 中打开目标地图
2. 菜单栏找到 **OA Map Exporter** 工具
3. 配置参数：
   - **Map Name**：地图名称（用于输出文件命名）
   - **Height Grid Res**：地形高度采样精度（米，默认 10）
   - **Water Grid Res**：水体采样精度（米，默认 10）
   - **Chunk Size**：实体导出分块大小（米，默认 1000）
   - **Chunk Sleep**：分块间延时（毫秒，默认 500，防止编辑器卡顿）
4. 点击 **Run Full Export**
5. 输出文件位于 `$profile:OA_MapExporter/<MapName>/`

## 输出格式

输出 JSON 兼容 OA_MapScanner v1.2 格式，可直接被 OpenArma 后端的地图导入接口解析。

```json
{
  "format_version": "1.2",
  "scanner_version": "WB_1.0.0",
  "timestamp": "2026-01-01T00:00:00Z",
  "map_name": "GM_Arland",
  "world_bounds": { "min": [0,0,0], "max": [8192,500,8192] }
}
```

## 文件结构

```
OA_MapExporter/
├── Scripts/WorkbenchGame/OAMapExporter/
│   └── OAMapExporterTool.c      Workbench 导出工具主逻辑
├── addon.gproj                  Enfusion 项目文件
└── resourceDatabase.rdb
```

## 许可证

[MIT](LICENSE)

## 关联项目

- **[OpenArma](https://github.com/chenhaha99/OpenArma)** — 后端 + 前端（Multi-Agent 平台）
- **[OpenArma-Mod-Main](https://github.com/chenhaha99/OpenArma-Mod-Main)** — 核心 AI 指挥官模组
- **[OpenArma-Mod-MapScanner](https://github.com/chenhaha99/OpenArma-Mod-MapScanner)** — 游戏内地图扫描工具
