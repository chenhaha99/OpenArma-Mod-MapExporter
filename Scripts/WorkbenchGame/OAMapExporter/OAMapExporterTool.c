// OA_MapExporter — Workbench World Editor tool for comprehensive map data export.
// Exports: entities, terrain heights, world metadata, roads, water, landmarks, POI.
// Output format compatible with OA_MapScanner v1.2 for direct backend import.

[WorkbenchToolAttribute(
	name: "OA Map Exporter",
	description: "Export comprehensive map data (entities, terrain, roads, landmarks, water) to JSON for OpenArma. Click 'Run Full Export' to start.",
	wbModules: {"WorldEditor"},
	awesomeFontCode: 0xf0ac)]
class OAMapExporterTool: WorldEditorTool
{
	[Attribute("GM_Arland", UIWidgets.Auto, "Map name for output files", "", null, "General")]
	string m_MapName;

	[Attribute("10", UIWidgets.Auto, "Terrain height grid resolution in meters", "", null, "Terrain")]
	int m_HeightGridRes;

	[Attribute("10", UIWidgets.Auto, "Water grid resolution in meters", "", null, "Water")]
	int m_WaterGridRes;

	[Attribute("1000", UIWidgets.Auto, "Entity chunk size in meters (for chunked export)", "", null, "Entities")]
	int m_ChunkSize;

	[Attribute("500", UIWidgets.Auto, "Sleep between chunks in ms (stability)", "", null, "Timing")]
	int m_ChunkSleepMs;

	private World m_World;

	[ButtonAttribute("Run Full Export")]
	void RunFullExport()
	{
		if (!Init()) return;

		vector terrainDims = SCR_WorldEditorToolHelper.GetTerrainDimensions();
		float sizeX = terrainDims[0];
		float sizeZ = terrainDims[2];
		vector worldMins = Vector(0, 0, 0);
		vector worldMaxs = Vector(sizeX, terrainDims[1], sizeZ);

		Print("==============================================");
		PrintFormat("[OA_MapExporter] Starting full export for: %1", m_MapName);
		PrintFormat("[OA_MapExporter] World bounds: %1 to %2", worldMins, worldMaxs);
		PrintFormat("[OA_MapExporter] Size: %1 x %2 m", sizeX, sizeZ);
		Print("==============================================");

		string basePath = "$profile:OA_MapExporter";
		FileIO.MakeDirectory(basePath);
		string outputDir = string.Format("%1/%2", basePath, m_MapName);
		FileIO.MakeDirectory(outputDir);

		ref array<string> mainLines = {};
		mainLines.Insert("{");
		mainLines.Insert("  \"format_version\": \"1.2\",");
		mainLines.Insert("  \"scanner_version\": \"WB_1.0.0\",");

		int year, month, day, hour, minute, second;
		System.GetYearMonthDay(year, month, day);
		System.GetHourMinuteSecond(hour, minute, second);
		string dateStr = string.Format("%1-%2-%3T%4:%5:%6Z",
			year, PadNum(month), PadNum(day), PadNum(hour), PadNum(minute), PadNum(second));
		mainLines.Insert(string.Format("  \"scan_date\": \"%1\",", dateStr));

		// World metadata
		mainLines.Insert(string.Format("  \"map_name\": \"%1\",", m_MapName));
		mainLines.Insert(string.Format("  \"map_size_x\": %1,", sizeX));
		mainLines.Insert(string.Format("  \"map_size_z\": %1,", sizeZ));
		mainLines.Insert(string.Format("  \"map_offset_x\": %1,", worldMins[0]));
		mainLines.Insert(string.Format("  \"map_offset_z\": %1,", worldMins[2]));

		float maxElev = SampleMaxElevation(worldMins, worldMaxs);
		mainLines.Insert(string.Format("  \"max_elevation\": %1,", maxElev));

		int totalEntities = m_World.GetNumEntities(0);
		mainLines.Insert(string.Format("  \"total_entity_count\": %1,", totalEntities));

		bool hasOcean = m_World.IsOcean();
		mainLines.Insert(string.Format("  \"has_ocean\": %1,", BoolStr(hasOcean)));
		if (hasOcean)
		{
			float oceanH = m_World.GetOceanBaseHeight();
			mainLines.Insert(string.Format("  \"ocean_base_height\": %1,", oceanH));
		}

		mainLines.Insert(string.Format("  \"world_bounds_min\": \"%1 %2 %3\",", worldMins[0], worldMins[1], worldMins[2]));
		mainLines.Insert(string.Format("  \"world_bounds_max\": \"%1 %2 %3\",", worldMaxs[0], worldMaxs[1], worldMaxs[2]));

		// Phase 1: Landmarks (try MapEntity)
		Print("[OA_MapExporter] Phase 1/5: Trying landmarks via MapEntity...");
		ExportLandmarks(mainLines);

		// Phase 2: Roads (try RoadNetworkManager)
		Print("[OA_MapExporter] Phase 2/5: Trying roads...");
		ExportRoads(mainLines, worldMins, worldMaxs);

		// Phase 3: Terrain height grid
		Print("[OA_MapExporter] Phase 3/5: Sampling terrain heights...");
		ExportHeightGrid(mainLines, worldMins, worldMaxs);

		// Phase 4: Water grid
		Print("[OA_MapExporter] Phase 4/5: Sampling water grid...");
		ExportWaterGrid(mainLines, worldMins, worldMaxs);

		// Phase 5: Entity chunks
		Print("[OA_MapExporter] Phase 5/5: Scanning entities in chunks...");
		ref array<string> chunkRefs = {};
		ExportEntityChunks(outputDir, worldMins, worldMaxs, chunkRefs);

		// Write chunk references
		mainLines.Insert("  \"entity_chunks\": [");
		for (int c = 0; c < chunkRefs.Count(); c++)
		{
			string comma = "";
			if (c < chunkRefs.Count() - 1) comma = ",";
			mainLines.Insert("    " + chunkRefs[c] + comma);
		}
		mainLines.Insert("  ]");

		mainLines.Insert("}");

		// Write main file
		string mainPath = string.Format("%1/%2_mapdata.json", outputDir, m_MapName);
		FileHandle fh = FileIO.OpenFile(mainPath, FileMode.WRITE);
		if (fh)
		{
			foreach (string line : mainLines)
				fh.WriteLine(line);
			fh.Close();
			PrintFormat("[OA_MapExporter] Main file written: %1 (%2 lines)", mainPath, mainLines.Count());
		}
		else
		{
			Print("[OA_MapExporter] ERROR: Failed to write main file!", LogLevel.ERROR);
		}

		Print("==============================================");
		Print("[OA_MapExporter] === Export complete! ===");
		PrintFormat("[OA_MapExporter] Output: %1", mainPath);
		Print("==============================================");
	}

	[ButtonAttribute("Test APIs")]
	void TestAPIs()
	{
		if (!Init()) return;

		Print("=== OA_MapExporter API Probe ===");

		PrintFormat("[PROBE] BaseWorld.GetSurfaceY(100,100) = %1", m_World.GetSurfaceY(100, 100));
		PrintFormat("[PROBE] BaseWorld.GetNumEntities(0) = %1", m_World.GetNumEntities(0));
		PrintFormat("[PROBE] BaseWorld.IsOcean() = %1", m_World.IsOcean());

		PrintFormat("[PROBE] WorldEditorAPI.GetTerrainSurfaceY(100,100) = %1", m_API.GetTerrainSurfaceY(100, 100));

		vector dims = SCR_WorldEditorToolHelper.GetTerrainDimensions();
		PrintFormat("[PROBE] TerrainDimensions = %1", dims);

		m_World.QueryEntitiesByAABB(
			Vector(100, -1000, 100),
			Vector(200, 1000, 200),
			null,
			null,
			EQueryEntitiesFlags.ALL
		);
		Print("[PROBE] QueryEntitiesByAABB: executed OK");

		MapEntity mapEnt = MapEntity.Cast(m_World.FindEntityByName("MapEntity"));
		if (mapEnt)
		{
			Print("[PROBE] MapEntity: FOUND");
			ref array<MapItem> items = {};
			int itemCount = mapEnt.GetInsideRect(items, Vector(0, 0, 0), Vector(5000, 0, 5000));
			PrintFormat("[PROBE] MapEntity.GetInsideRect: %1 items", itemCount);
		}
		else
		{
			Print("[PROBE] MapEntity: NOT FOUND (expected in editor mode)");
		}

		IEntity aiWorldEnt = m_World.FindEntityByName("AIWorld");
		if (aiWorldEnt)
		{
			ChimeraAIWorld aiWorld = ChimeraAIWorld.Cast(aiWorldEnt);
			if (aiWorld)
			{
				RoadNetworkManager roadMgr = aiWorld.GetRoadNetworkManager();
				if (roadMgr)
				{
					ref array<BaseRoad> roads = {};
					roadMgr.GetRoadsInAABB(Vector(0, -1000, 0), Vector(5000, 1000, 5000), roads);
					PrintFormat("[PROBE] RoadNetworkManager: FOUND, %1 roads in test area", roads.Count());
				}
				else
					Print("[PROBE] RoadNetworkManager: NULL");
			}
			else
				Print("[PROBE] ChimeraAIWorld: CAST FAILED on entity");
		}
		else
		{
			Print("[PROBE] AIWorld entity: NOT FOUND");
		}

		EWaterSurfaceType waterType;
		float lakeArea;
		float waterY = SCR_WorldTools.GetWaterSurfaceY(m_World, Vector(100, 0, 100), waterType, lakeArea);
		PrintFormat("[PROBE] SCR_WorldTools.GetWaterSurfaceY = %1, type=%2, lakeArea=%3", waterY, waterType, lakeArea);

		Print("=== Probe Complete ===");
	}

	// ========================================
	// Initialization
	// ========================================

	bool Init()
	{
		if (!m_API)
		{
			Print("[OA_MapExporter] ERROR: WorldEditorAPI not available!", LogLevel.ERROR);
			return false;
		}

		m_World = m_API.GetWorld();
		if (!m_World)
		{
			Print("[OA_MapExporter] ERROR: World not loaded!", LogLevel.ERROR);
			return false;
		}

		return true;
	}

	// ========================================
	// Phase 1: Landmarks
	// ========================================

	void ExportLandmarks(notnull array<string> lines)
	{
		lines.Insert("  \"landmarks\": [");

		MapEntity mapEnt = MapEntity.Cast(m_World.FindEntityByName("MapEntity"));
		if (!mapEnt)
		{
			Print("[OA_MapExporter]   MapEntity not found — trying descriptor scan...");
			ExportLandmarksByDescriptor(lines);
			lines.Insert("  ],");
			return;
		}

		mapEnt.AbsorbData();

		ref array<MapItem> items = {};
		vector worldMin = Vector(0, 0, 0);
		vector worldMax = Vector(99999, 0, 99999);
		int count = mapEnt.GetInsideRect(items, worldMin, worldMax);
		PrintFormat("[OA_MapExporter]   MapEntity found, %1 items", count);

		bool first = true;
		foreach (MapItem item : items)
		{
			if (!first) lines.Insert(",");
			first = false;

			string name = item.GetDisplayName();
			vector pos = item.GetPos();
			int baseType = item.GetBaseType();
			float angle = item.GetAngle();
			float range = item.GetRange();
			int priority = item.GetPriority();

			// Resolve StringTable IDs to localized names (en + zh-Hans)
			string nameRaw = "";
			string nameEn = "";
			string nameZh = "";
			if (name.StartsWith("#"))
			{
				nameRaw = name;
				
				string origLang;
				WidgetManager.GetLanguage(origLang);
				
				WidgetManager.SetLanguage("en_us");
				string enResult = WidgetManager.Translate(name);
				if (enResult != "" && enResult != name)
					nameEn = enResult;
				
				WidgetManager.SetLanguage("zh_hans");
				string zhResult = WidgetManager.Translate(name);
				if (zhResult != "" && zhResult != name && zhResult != nameEn)
					nameZh = zhResult;
				
				WidgetManager.SetLanguage(origLang);
				
				if (nameEn != "")
					name = nameEn;
			}

			string entry = "    {";
			entry += string.Format("\"type\": \"mapitem\", \"name\": \"%1\", ", EscJson(name));
			if (nameRaw != "")
				entry += string.Format("\"name_raw\": \"%1\", ", EscJson(nameRaw));
			if (nameEn != "")
				entry += string.Format("\"name_en\": \"%1\", ", EscJson(nameEn));
			if (nameZh != "")
				entry += string.Format("\"name_zh\": \"%1\", ", EscJson(nameZh));
			entry += string.Format("\"position\": [%1, %2, %3], ", pos[0], pos[1], pos[2]);
			entry += string.Format("\"base_type\": %1, \"angle\": %2, ", baseType, angle);
			entry += string.Format("\"range\": %1, \"priority\": %2", range, priority);
			entry += "}";
			lines.Insert(entry);
		}

		lines.Insert("  ],");
		PrintFormat("[OA_MapExporter]   Landmarks done: %1", count);
	}

	void ExportLandmarksByDescriptor(notnull array<string> lines)
	{
		ref array<IEntity> descEntities = {};
		m_World.QueryEntitiesByAABB(
			Vector(0, -1000, 0),
			Vector(99999, 1000, 99999),
			this.CollectAllCallback,
			this.FilterDescriptorCallback,
			EQueryEntitiesFlags.ALL
		);
		Print("[OA_MapExporter]   Descriptor-based landmark scan not implemented in this version");
	}

	bool FilterDescriptorCallback(IEntity e)
	{
		if (e.FindComponent(MapDescriptorComponent))
			return true;
		return false;
	}

	// ========================================
	// Phase 2: Roads
	// ========================================

	void ExportRoads(notnull array<string> lines, vector worldMins, vector worldMaxs)
	{
		lines.Insert("  \"roads\": [");

		RoadNetworkManager roadMgr;
		IEntity aiWorldEnt = m_World.FindEntityByName("AIWorld");
		if (aiWorldEnt)
		{
			ChimeraAIWorld aiWorld = ChimeraAIWorld.Cast(aiWorldEnt);
			if (aiWorld)
				roadMgr = aiWorld.GetRoadNetworkManager();
		}

		if (!roadMgr)
		{
			Print("[OA_MapExporter]   RoadNetworkManager not available — skipping roads");
			lines.Insert("  ],");
			return;
		}

		ref array<BaseRoad> allRoads = {};
		float cellSize = Math.Max(worldMaxs[0] - worldMins[0], worldMaxs[2] - worldMins[2]) / 3.0;
		int totalRoads = 0;
		bool first = true;

		int colsR = Math.Ceil((worldMaxs[0] - worldMins[0]) / cellSize);
		int rowsR = Math.Ceil((worldMaxs[2] - worldMins[2]) / cellSize);

		for (int cx = 0; cx < colsR; cx++)
		{
			for (int cz = 0; cz < rowsR; cz++)
			{
				float minX = worldMins[0] + cx * cellSize;
				float minZ = worldMins[2] + cz * cellSize;
				float maxX = minX + cellSize;
				float maxZ = minZ + cellSize;

				ref array<BaseRoad> cellRoads = {};
				roadMgr.GetRoadsInAABB(
					Vector(minX, -1000, minZ),
					Vector(maxX, 1000, maxZ),
					cellRoads
				);

				foreach (BaseRoad road : cellRoads)
				{
					ref array<vector> points = {};
					int ptCount = road.GetPoints(points);
					if (ptCount < 2) continue;

					if (!first) lines.Insert(",");
					first = false;

					float width = road.GetWidth();

					string entry = "    {\"points\": [";
					for (int p = 0; p < points.Count(); p++)
					{
						if (p > 0) entry += ",";
						entry += string.Format("[%1,%2,%3]", points[p][0], points[p][1], points[p][2]);
					}
					entry += string.Format("], \"width\": %1}", width);
					lines.Insert(entry);
					totalRoads++;
				}
			}
		}

		lines.Insert("  ],");
		PrintFormat("[OA_MapExporter]   Roads done: %1 segments", totalRoads);
	}

	// ========================================
	// Phase 3: Terrain Height Grid
	// ========================================

	void ExportHeightGrid(notnull array<string> lines, vector worldMins, vector worldMaxs)
	{
		float rangeX = worldMaxs[0] - worldMins[0];
		float rangeZ = worldMaxs[2] - worldMins[2];
		int cols = Math.Ceil(rangeX / m_HeightGridRes);
		int rows = Math.Ceil(rangeZ / m_HeightGridRes);

		float minElev = 99999;
		float maxElev = -99999;

		lines.Insert("  \"height_grid\": {");
		lines.Insert(string.Format("    \"resolution\": %1,", m_HeightGridRes));
		lines.Insert(string.Format("    \"rows\": %1,", rows));
		lines.Insert(string.Format("    \"cols\": %1,", cols));
		lines.Insert("    \"data\": [");

		for (int r = 0; r < rows; r++)
		{
			string rowStr = "      [";
			for (int c = 0; c < cols; c++)
			{
				float x = worldMins[0] + c * m_HeightGridRes + m_HeightGridRes * 0.5;
				float z = worldMins[2] + r * m_HeightGridRes + m_HeightGridRes * 0.5;
				float h = m_API.GetTerrainSurfaceY(x, z);

				if (h < minElev) minElev = h;
				if (h > maxElev) maxElev = h;

				if (c > 0) rowStr += ",";
				rowStr += string.Format("%1", h);
			}
			string comma = "";
			if (r < rows - 1) comma = ",";
			rowStr += "]" + comma;
			lines.Insert(rowStr);

			if (r % 10 == 0)
				PrintFormat("[OA_MapExporter]   Height row %1/%2", r, rows);
		}

		lines.Insert("    ]");
		lines.Insert("  },");
		lines.Insert(string.Format("  \"min_elevation\": %1,", minElev));
		lines.Insert(string.Format("  \"max_elevation_precise\": %1,", maxElev));
		PrintFormat("[OA_MapExporter]   Height grid done: %1x%2 (%3 samples), range %4 to %5",
			cols, rows, cols * rows, minElev, maxElev);
	}

	// ========================================
	// Phase 4: Water Grid
	// ========================================

	void ExportWaterGrid(notnull array<string> lines, vector worldMins, vector worldMaxs)
	{
		float rangeX = worldMaxs[0] - worldMins[0];
		float rangeZ = worldMaxs[2] - worldMins[2];
		int cols = Math.Ceil(rangeX / m_WaterGridRes);
		int rows = Math.Ceil(rangeZ / m_WaterGridRes);

		lines.Insert("  \"water_grid\": {");
		lines.Insert(string.Format("    \"resolution\": %1,", m_WaterGridRes));
		lines.Insert(string.Format("    \"rows\": %1,", rows));
		lines.Insert(string.Format("    \"cols\": %1,", cols));
		lines.Insert("    \"data\": [");

		int waterCells = 0;

		for (int r = 0; r < rows; r++)
		{
			string rowStr = "      [";
			for (int c = 0; c < cols; c++)
			{
				float x = worldMins[0] + c * m_WaterGridRes + m_WaterGridRes * 0.5;
				float z = worldMins[2] + r * m_WaterGridRes + m_WaterGridRes * 0.5;

			EWaterSurfaceType waterType;
			float lakeArea;
			float waterY = SCR_WorldTools.GetWaterSurfaceY(m_World, Vector(x, 0, z), waterType, lakeArea);
			float terrainY = m_API.GetTerrainSurfaceY(x, z);

			int wt = waterType;
			float depth = 0;
			if (waterType != EWaterSurfaceType.WST_NONE)
			{
				depth = waterY - terrainY;
				if (depth < 0) depth = 0;
				waterCells++;
			}

			if (c > 0) rowStr += ",";
			rowStr += string.Format("[%1,%2,%3]", wt, depth, lakeArea);
			}
			string comma = "";
			if (r < rows - 1) comma = ",";
			rowStr += "]" + comma;
			lines.Insert(rowStr);
		}

		lines.Insert("    ]");
		lines.Insert("  },");
		PrintFormat("[OA_MapExporter]   Water grid done: %1x%2, %3 water cells", cols, rows, waterCells);
	}

	// ========================================
	// Phase 5: Entity Chunks
	// ========================================

	private ref array<IEntity> m_aChunkEntities;

	void ExportEntityChunks(string outputDir, vector worldMins, vector worldMaxs, notnull array<string> chunkRefs)
	{
		float rangeX = worldMaxs[0] - worldMins[0];
		float rangeZ = worldMaxs[2] - worldMins[2];
		int chunksX = Math.Ceil(rangeX / m_ChunkSize);
		int chunksZ = Math.Ceil(rangeZ / m_ChunkSize);
		int totalChunks = chunksX * chunksZ;
		int chunksDone = 0;
		int totalEntities = 0;

		for (int cx = 0; cx < chunksX; cx++)
		{
			for (int cz = 0; cz < chunksZ; cz++)
			{
				float minX = worldMins[0] + cx * m_ChunkSize;
				float minZ = worldMins[2] + cz * m_ChunkSize;
				float maxX = Math.Min(minX + m_ChunkSize, worldMaxs[0]);
				float maxZ = Math.Min(minZ + m_ChunkSize, worldMaxs[2]);

				string chunkName = string.Format("chunk_%1_%2", minX, minZ);

				m_aChunkEntities = new array<IEntity>();
				m_World.QueryEntitiesByAABB(
					Vector(minX, -10000, minZ),
					Vector(maxX, 10000, maxZ),
					this.CollectAllCallback,
					null,
					EQueryEntitiesFlags.STATIC
				);

				int entCount = m_aChunkEntities.Count();
				totalEntities += entCount;

				ref array<string> entityLines = {};

			foreach (IEntity ent : m_aChunkEntities)
			{
				vector pos = ent.GetOrigin();
				vector ypr = ent.GetYawPitchRoll();

				EntityPrefabData prefabData = ent.GetPrefabData();
				string prefabName = "";
				if (prefabData) prefabName = prefabData.GetPrefabName();

				string entName = ent.GetName();
				IEntitySource entSrc = m_API.EntityToSource(ent);
				if (entName == "" && entSrc)
					entName = m_API.GetEntityNiceName(entSrc);

			vector entMins, entMaxs;
			ent.GetBounds(entMins, entMaxs);
			float sX = entMaxs[0] - entMins[0];
			float sY = entMaxs[1] - entMins[1];
			float sZ = entMaxs[2] - entMins[2];

			vector c0 = ent.CoordToParent({entMins[0], 0, entMins[2]});
			vector c1 = ent.CoordToParent({entMaxs[0], 0, entMins[2]});
			vector c2 = ent.CoordToParent({entMaxs[0], 0, entMaxs[2]});
			vector c3 = ent.CoordToParent({entMins[0], 0, entMaxs[2]});

			string eLine = string.Format("{\"pfb\":\"%1\",", EscJson(prefabName));
			eLine += string.Format("\"pos\":[%1,%2,%3],", pos[0], pos[1], pos[2]);
			eLine += string.Format("\"sz\":[%1,%2,%3],", sX, sY, sZ);
			eLine += string.Format("\"rot\":%1,", ypr[0]);
			eLine += string.Format("\"corners\":[[%1,%2],[%3,%4],[%5,%6],[%7,%8]],",
				c0[0], c0[2], c1[0], c1[2], c2[0], c2[2], c3[0], c3[2]);
			eLine += string.Format("\"n\":\"%1\"}", EscJson(entName));
				entityLines.Insert(eLine);
			}

				string chunkPath = string.Format("%1/%2_%3.jsonl", outputDir, m_MapName, chunkName);
				FileHandle chunkFh = FileIO.OpenFile(chunkPath, FileMode.WRITE);
				if (chunkFh)
				{
					string header = string.Format("{\"chunk\":\"%1\",\"min_x\":%2,\"min_z\":%3,\"size\":%4,\"entities\":%5}",
						chunkName, minX, minZ, m_ChunkSize, entCount);
					chunkFh.WriteLine(header);

					foreach (string el : entityLines)
						chunkFh.WriteLine(el);

					chunkFh.Close();
				}

				string chunkRef = string.Format("{\"name\":\"%1\",\"file\":\"%2_%3.jsonl\",\"entities\":%4,\"min_x\":%5,\"min_z\":%6}",
					chunkName, m_MapName, chunkName, entCount, minX, minZ);
				chunkRefs.Insert(chunkRef);

				chunksDone++;
				if (chunksDone % 4 == 0 || chunksDone == totalChunks)
					PrintFormat("[OA_MapExporter]   Chunk %1/%2 (%3 entities so far)", chunksDone, totalChunks, totalEntities);

				m_aChunkEntities = null;

				if (m_ChunkSleepMs > 0)
					Sleep(m_ChunkSleepMs);
			}
		}

		PrintFormat("[OA_MapExporter]   Entity export done: %1 total entities in %2 chunks", totalEntities, chunksDone);
	}

	bool CollectAllCallback(IEntity e)
	{
		if (m_aChunkEntities)
			m_aChunkEntities.Insert(e);
		return true;
	}

	// ========================================
	// Helpers
	// ========================================

	float SampleMaxElevation(vector worldMins, vector worldMaxs)
	{
		float maxE = -99999;
		float step = (worldMaxs[0] - worldMins[0]) / 20.0;
		for (float x = worldMins[0]; x <= worldMaxs[0]; x += step)
		{
			for (float z = worldMins[2]; z <= worldMaxs[2]; z += step)
			{
				float h = m_API.GetTerrainSurfaceY(x, z);
				if (h > maxE) maxE = h;
			}
		}
		return maxE;
	}

	string PadNum(int val)
	{
		if (val < 10) return "0" + val.ToString();
		return val.ToString();
	}

	string BoolStr(bool val)
	{
		if (val) return "true";
		return "false";
	}

	string EscJson(string s)
	{
		string bs = "\\";
		string qt = "\"";
		s.Replace(bs, bs + bs);
		s.Replace(qt, bs + qt);
		return s;
	}

	override void OnBeforeUnloadWorld()
	{
		m_World = null;
	}
}
