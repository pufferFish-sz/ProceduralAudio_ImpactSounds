--[[
  Combine L/R item pairs to mono
  ------------------------------
  Select exactly two tracks (e.g. the Left and Right recordings). For every
  item on the upper selected track, the script finds the item on the lower
  selected track that starts at (nearly) the same time, sums the two as they
  play (item/take volume, take channel mode, take FX and item fades are all
  respected because audio is read pre-track-FX from the tracks), and writes
  a mono 32-bit float WAV. The new item is placed at the same position on the
  track directly below the lower selected track (one is created if missing).

  Output files go to the project's media/recording folder.
]]

-------------------------------------------------------------------------------
-- Settings
-------------------------------------------------------------------------------
local GAIN          = 0.8   -- 0.5 = average of L and R (-6 dB, safe from clipping); 1.0 = plain sum
local INVERT_SECOND = false -- true = flip polarity of the lower track before summing (L - R)
local MATCH_TOL     = 0.10  -- seconds: max start-time difference to treat two items as a pair
local BLOCK         = 4096  -- samples per read block
local NAME_SUFFIX   = "_mono"

-------------------------------------------------------------------------------
local function msg(s) reaper.ShowMessageBox(s, "Combine L/R to mono", 0) end

local function get_items(track)
  local t = {}
  for i = 0, reaper.CountTrackMediaItems(track) - 1 do
    local it = reaper.GetTrackMediaItem(track, i)
    local pos = reaper.GetMediaItemInfo_Value(it, "D_POSITION")
    local len = reaper.GetMediaItemInfo_Value(it, "D_LENGTH")
    t[#t + 1] = { item = it, pos = pos, len = len, used = false }
  end
  table.sort(t, function(a, b) return a.pos < b.pos end)
  return t
end

local function find_partner(list, pos)
  local best, bestd = nil, math.huge
  for _, e in ipairs(list) do
    if not e.used then
      local d = math.abs(e.pos - pos)
      if d < bestd then best, bestd = e, d end
    end
  end
  if best and bestd <= MATCH_TOL then return best end
  return nil
end

local function sanitize(s)
  s = s:gsub("%.[%w]+$", "")          -- drop file extension
  s = s:gsub("[\\/:%*%?\"<>|]", "_")  -- illegal filename chars
  if s == "" then s = "item" end
  return s
end

local function unique_path(dir, base)
  local p = dir .. "/" .. base .. ".wav"
  local n = 1
  while reaper.file_exists(p) do
    p = string.format("%s/%s_%02d.wav", dir, base, n)
    n = n + 1
  end
  return p
end

local function item_sample_rate(item)
  local take = reaper.GetActiveTake(item)
  if take then
    local src = reaper.GetMediaItemTake_Source(take)
    local sr = src and reaper.GetMediaSourceSampleRate(src) or 0
    if sr and sr > 0 then return math.floor(sr + 0.5) end
  end
  local sr = reaper.GetSetProjectInfo(0, "PROJECT_SRATE", 0, false)
  if sr and sr > 0 then return math.floor(sr + 0.5) end
  return 48000
end

local function take_name(item)
  local take = reaper.GetActiveTake(item)
  if not take then return "item" end
  local _, name = reaper.GetSetMediaItemTakeInfo_String(take, "P_NAME", "", false)
  return name
end

-- Mono 32-bit float WAV writer
local function write_wav(path, sr, samples_fn, nframes)
  local f, err = io.open(path, "wb")
  if not f then return false, err end
  local data_bytes = nframes * 4
  f:write("RIFF", string.pack("<I4", 36 + data_bytes), "WAVE")
  f:write("fmt ", string.pack("<I4I2I2I4I4I2I2", 16, 3, 1, sr, sr * 4, 4, 32))
  f:write("data", string.pack("<I4", data_bytes))
  samples_fn(function(block, n)
    f:write(string.pack("<" .. string.rep("f", n), table.unpack(block, 1, n)))
  end)
  f:close()
  return true
end

-- Read [t0, t0 + nframes/sr) from both tracks (pre track FX), mix, hand blocks to sink.
local function render_pair(trA, trB, t0, nframes, sr, sink)
  local accA = reaper.CreateTrackAudioAccessor(trA)
  local accB = reaper.CreateTrackAudioAccessor(trB)
  local bufA = reaper.new_array(BLOCK * 2)
  local bufB = reaper.new_array(BLOCK * 2)
  local out  = {}
  local signB = INVERT_SECOND and -1 or 1
  local peak = 0

  local done = 0
  while done < nframes do
    local n = math.min(BLOCK, nframes - done)
    local t = t0 + done / sr
    bufA.clear(); bufB.clear()
    reaper.GetAudioAccessorSamples(accA, sr, 2, t, n, bufA)
    reaper.GetAudioAccessorSamples(accB, sr, 2, t, n, bufB)
    local a = bufA.table(1, n * 2)
    local b = bufB.table(1, n * 2)
    for i = 1, n do
      local j = 2 * i - 1
      -- each track is summed to mono first (a mono item on a stereo track appears on both channels)
      local ma = 0.5 * (a[j] + a[j + 1])
      local mb = 0.5 * (b[j] + b[j + 1])
      local s = GAIN * (ma + signB * mb)
      out[i] = s
      local as = math.abs(s)
      if as > peak then peak = as end
    end
    sink(out, n)
    done = done + n
  end

  reaper.DestroyAudioAccessor(accA)
  reaper.DestroyAudioAccessor(accB)
  return peak
end

-------------------------------------------------------------------------------
local function main()
  if reaper.CountSelectedTracks(0) ~= 2 then
    msg("Select exactly two tracks (the L and R tracks).")
    return
  end

  local trA = reaper.GetSelectedTrack(0, 0)
  local trB = reaper.GetSelectedTrack(0, 1)
  local idxB = math.floor(reaper.GetMediaTrackInfo_Value(trB, "IP_TRACKNUMBER")) -- 1-based

  -- Target: track directly below the lower selected track
  local target = reaper.GetTrack(0, idxB) -- 0-based index idxB == next track
  if not target then
    reaper.InsertTrackAtIndex(idxB, true)
    target = reaper.GetTrack(0, idxB)
    reaper.GetSetMediaTrackInfo_String(target, "P_NAME", "Mono", true)
  end

  local itemsA = get_items(trA)
  local itemsB = get_items(trB)
  if #itemsA == 0 then msg("The first selected track has no items.") return end

  local outdir = reaper.GetProjectPath("")
  reaper.RecursiveCreateDirectory(outdir, 0)

  local made, skipped, clipped = 0, {}, {}

  for _, ea in ipairs(itemsA) do
    local eb = find_partner(itemsB, ea.pos)
    if not eb then
      skipped[#skipped + 1] = string.format("%.3fs  %s", ea.pos, take_name(ea.item))
    else
      eb.used = true
      local t0 = math.min(ea.pos, eb.pos)
      local t1 = math.max(ea.pos + ea.len, eb.pos + eb.len)
      local sr = item_sample_rate(ea.item)
      local nframes = math.floor((t1 - t0) * sr + 0.5)

      local base = sanitize(take_name(ea.item)) .. NAME_SUFFIX
      local path = unique_path(outdir, base)

      local peak
      local ok, err = write_wav(path, sr, function(sink)
        peak = render_pair(trA, trB, t0, nframes, sr, sink)
      end, nframes)

      if not ok then
        msg("Could not write file:\n" .. path .. "\n" .. tostring(err))
        return
      end

      local item = reaper.AddMediaItemToTrack(target)
      reaper.SetMediaItemInfo_Value(item, "D_POSITION", t0)
      reaper.SetMediaItemInfo_Value(item, "D_LENGTH", nframes / sr)
      reaper.SetMediaItemInfo_Value(item, "D_FADEINLEN", 0)
      reaper.SetMediaItemInfo_Value(item, "D_FADEOUTLEN", 0)
      local take = reaper.AddTakeToMediaItem(item)
      reaper.SetMediaItemTake_Source(take, reaper.PCM_Source_CreateFromFile(path))
      reaper.GetSetMediaItemTakeInfo_String(take, "P_NAME", base, true)

      made = made + 1
      if peak and peak > 1.0 then
        clipped[#clipped + 1] = string.format("%s (peak %.1f dBFS)", base, 20 * math.log(peak, 10))
      end
    end
  end

  reaper.Main_OnCommand(40047, 0) -- Peaks: Build any missing peaks
  reaper.UpdateArrangement()

  local report = string.format("Created %d mono item(s).", made)
  if #skipped > 0 then
    report = report .. "\n\nNo partner found for:\n" .. table.concat(skipped, "\n")
  end
  local unmatchedB = 0
  for _, eb in ipairs(itemsB) do
    if not eb.used then
      unmatchedB = unmatchedB + 1
      report = report .. string.format("\nUnmatched on 2nd track: %.3fs  %s", eb.pos, take_name(eb.item))
    end
  end
  if #clipped > 0 then
    report = report .. "\n\nAbove 0 dBFS (float file, not clipped, but turn down before export):\n"
      .. table.concat(clipped, "\n")
  end
  if #skipped > 0 or unmatchedB > 0 or #clipped > 0 or made == 0 then msg(report) end
end

reaper.Undo_BeginBlock()
reaper.PreventUIRefresh(1)
main()
reaper.PreventUIRefresh(-1)
reaper.Undo_EndBlock("Combine L/R item pairs to mono", -1)
