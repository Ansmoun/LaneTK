-- images.lua: API unificada de imágenes (B1, BRAVO).
--
-- Una sola puerta de entrada para decodificar, escalar, leer cabeceras
-- y metadatos, con una cache LRU EN MEMORIA con presupuesto de bytes
-- (el Celeron 847 tiene 2 GB: sin límite, las miniaturas matan al
-- equipo). Los consumidores actuales (thumbs.lua, icons.lua, wallpaper)
-- migran cuando ALFA lo ordene; este módulo no toca nada existente.
--
-- Formatos: todo lo que decodifique gdk-pixbuf (PNG, JPEG, WebP, GIF,
-- BMP, TIFF...) más SVG vía libresvg.
--
-- API:
--   M.decode(path)            -> cairo_surface | nil, err
--   M.decode_scaled(path,w,h) -> cairo_surface | nil, err (encaja, aspect ratio)
--   M.info(path)              -> { width, height } | nil, err (solo cabecera)
--   M.metadata(path)          -> { width, height, size, text? } | nil, err
--   M.surface(path, w, h)     -> cairo_surface | nil, err (LRU en memoria)
--   M.surface_for_decode(path)  -- alias de decode para consumidores
--   M.lru_new(bytes)          -> LRU genérico (testeable sin cairo)
--   M.configure({ budget_bytes=... }) / M.stats() / M.clear()
--
-- El presupuesto se mide en bytes de surface ARGB32 (4 por pixel).
-- PNG va por cairo nativo (siempre disponible, sin módulos externos);
-- el resto (JPEG, WebP, ...) por gdk-pixbuf cuando funcione.

local ffi = require("ffi")
local gdk = require("lib.gdk_pixbuf")
local png_meta = require("lib.png_meta")
local fs = require("lib.fs")

local cdef_ok = pcall(require, "bindings.cdef.cairo")
if not cdef_ok then
    ffi.cdef[[
        int cairo_image_surface_get_width(cairo_surface_t *surface);
        int cairo_image_surface_get_height(cairo_surface_t *surface);
        cairo_surface_t *cairo_image_surface_create_from_png(const char *filename);
        cairo_surface_t *cairo_image_surface_create(int format, int width, int height);
        void cairo_scale(cairo_t *cr, double sx, double sy);
        void cairo_set_source_surface(cairo_t *cr, cairo_surface_t *surface, double x, double y);
        void cairo_set_operator(cairo_t *cr, int op);
        void cairo_paint(cairo_t *cr);
        cairo_t *cairo_create(cairo_surface_t *target);
        void cairo_destroy(cairo_t *cr);
        void cairo_surface_destroy(cairo_surface_t *surface);
        typedef struct { int status; } _cairo_status_only;
    ]]
end
local cairo = ffi.load("libcairo.so.2")
local CAIRO_FORMAT_ARGB32 = 0
local CAIRO_OPERATOR_SOURCE = 1

local M = {}

local function surface_bytes(surf)
    local w = cairo.cairo_image_surface_get_width(surf)
    local h = cairo.cairo_image_surface_get_height(surf)
    return w * h * 4
end

local function is_svg(path)
    return path:lower():sub(-4) == ".svg"
end

local function is_png(path)
    return path:lower():sub(-4) == ".png"
end

-- Cabecera PNG en Lua puro: IHDR está siempre en el primer chunk.
-- Devuelve w, h o nil. No decodifica ni un pixel.
local function png_header(path)
    local f = io.open(path, "rb")
    if not f then return nil end
    local head = f:read(24)
    f:close()
    if not head or #head < 24 then return nil end
    if head:sub(1, 8) ~= "\137PNG\r\n\026\n" then return nil end
    if head:sub(13, 16) ~= "IHDR" then return nil end
    local w = head:byte(17) * 16777216 + head:byte(18) * 65536
        + head:byte(19) * 256 + head:byte(20)
    local h = head:byte(21) * 16777216 + head:byte(22) * 65536
        + head:byte(23) * 256 + head:byte(24)
    if w <= 0 or h <= 0 then return nil end
    return w, h
end

-- Escala una surface con aspect-fit al rectángulo pedido (cairo).
local function scale_surface(surf, w, h)
    local w0 = cairo.cairo_image_surface_get_width(surf)
    local h0 = cairo.cairo_image_surface_get_height(surf)
    if w0 <= 0 or h0 <= 0 then return nil, "surface con dimensiones invalidas" end
    local scale = math.min(w / w0, h / h0)
    local dw = math.max(1, math.floor(w0 * scale + 0.5))
    local dh = math.max(1, math.floor(h0 * scale + 0.5))
    local out = cairo.cairo_image_surface_create(CAIRO_FORMAT_ARGB32, dw, dh)
    local st = cairo.cairo_surface_status(out)
    if st ~= 0 then
        cairo.cairo_surface_destroy(out)
        return nil, "cairo_image_surface_create status=" .. st
    end
    local cr = cairo.cairo_create(out)
    cairo.cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE)
    cairo.cairo_scale(cr, scale, scale)
    cairo.cairo_set_source_surface(cr, surf, 0, 0)
    cairo.cairo_paint(cr)
    cairo.cairo_destroy(cr)
    return out
end

-- ── LRU genérico con presupuesto de bytes ────────────────────────
-- Los pesos son números cualesquiera; aquí no se decodifica nada,
-- así que la lógica se testea sin cairo ni gdk.

local LRU = {}
LRU.__index = LRU

-- El LRU guarda cairo surfaces (cdata sin __gc): si no se destruyen
-- al salir de la cache, la memoria no vuelve NUNCA (fuga medida:
-- ~12.6 MB por foto de display x2). _free_value destruye si lo es.
-- lib.cairo expone destroy_surface, no cairo_surface_destroy: una
-- version anterior de _free_value llamaba a nil dentro de un pcall y
-- la fuga era total (~2.9 MB por eviccion, 375 MB en 120 decodes).
-- Destruir con el ffi.load local de este modulo: sin pasarela, sin
-- pcall que trague el fallo.
local function _free_value(v)
    if type(v) == "cdata" then
        cairo.cairo_surface_destroy(v)
    end
end

function M.lru_new(budget_bytes)
    return setmetatable({
        budget = budget_bytes or (48 * 1024 * 1024),
        used = 0,
        map = {},       -- key -> { value, bytes }
        order = {},     -- claves de LRU (1) a MRU (#order)
        hits = 0,
        misses = 0,
        evictions = 0,
    }, LRU)
end

function LRU:_touch(key)
    for i, k in ipairs(self.order) do
        if k == key then
            table.remove(self.order, i)
            self.order[#self.order + 1] = key
            return
        end
    end
end

function LRU:get(key)
    local e = self.map[key]
    if not e then
        self.misses = self.misses + 1
        return nil
    end
    self:_touch(key)
    self.hits = self.hits + 1
    return e.value
end

function LRU:put(key, value, bytes)
    bytes = bytes or 1
    -- Demasiado grande para el presupuesto: no se cachea (ni se
    -- expulsa todo lo demás por su culpa).
    if bytes > self.budget then return false end

    local old = self.map[key]
    if old then
        self.used = self.used - old.bytes
        _free_value(old.value)
        for i, k in ipairs(self.order) do
            if k == key then table.remove(self.order, i) break end
        end
    end
    self.map[key] = { value = value, bytes = bytes }
    self.used = self.used + bytes
    self.order[#self.order + 1] = key

    while self.used > self.budget and #self.order > 1 do
        local oldest = table.remove(self.order, 1)
        local e = self.map[oldest]
        if e then
            self.used = self.used - e.bytes
            _free_value(e.value)
            self.map[oldest] = nil
            self.evictions = self.evictions + 1
        end
    end
    return true
end

function LRU:remove(key)
    local e = self.map[key]
    if not e then return nil end
    self.used = self.used - e.bytes
    self.map[key] = nil
    for i, k in ipairs(self.order) do
        if k == key then table.remove(self.order, i) break end
    end
    _free_value(e.value)
    return e.value
end

function LRU:len()
    local n = 0
    for _ in pairs(self.map) do n = n + 1 end
    return n
end

function LRU:stats()
    return {
        entries = self:len(),
        bytes = self.used,
        budget = self.budget,
        hits = self.hits,
        misses = self.misses,
        evictions = self.evictions,
    }
end

-- ── cache por defecto del proceso ────────────────────────────────
-- 48 MiB de surfaces ARGB32 ~ 12 fotos de 1600x900 en miniaturas:
-- margen holgado para el presupuesto de 2 GB del Celeron 847.
local default_lru = M.lru_new(48 * 1024 * 1024)

function M.configure(opts)
    opts = opts or {}
    if opts.budget_bytes then
        default_lru = M.lru_new(opts.budget_bytes)
    end
end

function M.stats() return default_lru:stats() end
function M.clear()
    for _, e in pairs(default_lru.map) do _free_value(e.value) end
    default_lru = M.lru_new(default_lru.budget)
end

-- ── API de imágenes ──────────────────────────────────────────────

function M.decode(path)
    if is_svg(path) then
        local svg = require("lib.svg")
        return svg.load(path)
    end
    if is_png(path) then
        local surf = cairo.cairo_image_surface_create_from_png(path)
        local st = cairo.cairo_surface_status(surf)
        if st ~= 0 then
            cairo.cairo_surface_destroy(surf)
            return nil, "cairo png status=" .. st
        end
        return surf
    end
    return gdk.load(path)
end

function M.decode_scaled(path, w, h)
    if not w or not h then return nil, "decode_scaled: w y h obligatorios" end
    if is_svg(path) then
        local svg = require("lib.svg")
        return svg.load(path, w, h)
    end
    if is_png(path) then
        local surf, err = M.decode(path)
        if not surf then return nil, err end
        local out, serr = scale_surface(surf, w, h)
        cairo.cairo_surface_destroy(surf)
        return out, serr
    end
    return gdk.load_scaled(path, w, h)
end

-- Solo cabecera: no decodifica ni un pixel.
function M.info(path)
    if is_png(path) then
        local w, h = png_header(path)
        if not w then return nil, "PNG inválido o sin IHDR: " .. tostring(path) end
        return { width = w, height = h }
    end
    local w, h = gdk.file_info(path)
    if not w then return nil, "formato no reconocido: " .. tostring(path) end
    return { width = w, height = h }
end

-- Cabecera + tamaño en disco + chunks de texto (PNG).
function M.metadata(path)
    local info, err = M.info(path)
    if not info then return nil, err end
    local meta = {
        width = info.width,
        height = info.height,
        size = fs.size(path),
        format = is_svg(path) and "svg" or "raster",
    }
    if path:lower():sub(-4) == ".png" then
        local chunks = png_meta.read_text_chunks(path)
        if chunks and next(chunks) then meta.text = chunks end
        meta.format = "png"
    end
    return meta
end

-- Miniatura/escala en memoria con LRU. Clave: path#wxh.
function M.surface(path, w, h, opts)
    local lru = (opts and opts.lru) or default_lru
    local key = path .. "#" .. w .. "x" .. h
    local cached = lru:get(key)
    if cached then return cached end

    local surf, err = M.decode_scaled(path, w, h)
    if not surf then return nil, err end

    lru:put(key, surf, surface_bytes(surf))
    return surf
end

return M
