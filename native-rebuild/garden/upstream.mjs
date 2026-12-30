// Adapted from Token Garden by LAB256 LLC, revision 0245709 (MIT, see LICENSE).
// Retain upstream's token reconciliation. No server, prices, transcripts or workspace labels.
import fs from 'node:fs';
import path from 'node:path';
const codexNum = (v) => {
  if (v === null || v === undefined || v === "") return 0;
  const n = Number(String(v).replace(/,/g, ""));
  return Number.isFinite(n) && n > 0 ? Math.round(n) : 0;
};
const codexScalar = (v) =>
  typeof v === "string" || typeof v === "number" ? String(v) : "";
const CODEX_KEYS = ["input", "cached", "cacheWrite", "output", "total", "reasoning"];

function codexTokens(raw) {
  const input = codexNum(raw.input_tokens ?? raw.prompt_tokens ?? raw.input);
  const output = codexNum(raw.output_tokens ?? raw.completion_tokens ?? raw.output);
  return {
    input,
    cached: codexNum(raw.cached_input_tokens ?? raw.cached_tokens ?? raw.cache_read_input_tokens),
    cacheWrite: codexNum(raw.cache_write_input_tokens ?? raw.cache_creation_input_tokens),
    output,
    total: codexNum(raw.total_tokens ?? raw.tokens ?? input + output),
    reasoning: codexNum(raw.reasoning_output_tokens ?? raw.reasoning_tokens),
  };
}
const codexEqual = (a, b) => CODEX_KEYS.every((k) => a[k] === b[k]);
const codexNonzero = (t) => CODEX_KEYS.some((k) => t[k] > 0);
const codexDiff = (a, b) =>
  Object.fromEntries(CODEX_KEYS.map((k) => [k, Math.max(0, a[k] - b[k])]));
const codexSum = (items) =>
  Object.fromEntries(CODEX_KEYS.map((k) => [k, items.reduce((t, it) => t + it.tokens[k], 0)]));

function codexMaybeUsage(o) {
  if (!o || typeof o !== "object" || Array.isArray(o)) return false;
  if (o.type === "token_count_record" || o.type === "token_usage_record") return true;
  if (o.type === "event_msg" && o.payload && typeof o.payload === "object") {
    return o.payload.type === "token_count";
  }
  return (
    "total_token_usage" in o ||
    "last_token_usage" in o ||
    "token_usage" in o ||
    (typeof o.usage === "object" && o.usage !== null)
  );
}
function codexExtract(item) {
  if (!codexMaybeUsage(item)) return null;
  const payload = item.payload && typeof item.payload === "object" ? item.payload : item;
  const info = payload.info && typeof payload.info === "object" ? payload.info : payload;
  const isRequest = item.type === "token_count_record" || item.type === "token_usage_record";
  const raw = isRequest
    ? payload.usage
    : info.total_token_usage || info.usage || info.token_usage || info;
  if (!raw || typeof raw !== "object") return null;
  const last = !isRequest && (info.last_token_usage || payload.last_token_usage);
  const cumulative = !isRequest && info.total_token_usage ? codexTokens(info.total_token_usage) : null;
  const value = codexTokens(raw);
  const lastTokens = last && typeof last === "object" ? codexTokens(last) : null;
  if (!codexNonzero(value) && !codexNonzero(lastTokens || value)) return null;
  return {
    kind: isRequest ? "request" : cumulative || lastTokens ? "count" : "generic",
    tokens: value,
    cumulative,
    lastTokens,
    requestId: codexScalar(payload.response_id || payload.request_id || payload.requestId),
    sessionId: codexScalar(payload.session_id || payload.thread_id),
    turnId: codexScalar(payload.turn_id || payload.turnId),
  };
}

function createCodexTracker() {
  const sessions = new Map();
  function select(usage, context = {}) {
    if (!usage) return null;
    if (usage.kind === "generic") return usage.tokens;
    const sessionId = usage.sessionId || codexScalar(context.sessionId);
    if (!sessions.has(sessionId)) {
      sessions.set(sessionId, { previous: null, pending: [], ids: new Set() });
    }
    const session = sessions.get(sessionId);
    const turnId = usage.turnId || codexScalar(context.turnId);
    const requestId = usage.requestId;
    const duplicateId = requestId && session.ids.has(requestId);
    if (requestId) session.ids.add(requestId);
    if (usage.kind === "request") {
      if (duplicateId) return null;
      session.pending.push({ tokens: usage.tokens, turnId, requestId });
      return usage.tokens;
    }
    const previous = session.previous;
    const cumulative = usage.cumulative;
    if (cumulative && previous && codexEqual(cumulative, previous)) return null;
    const reset = cumulative && previous && cumulative.total < previous.total;
    const delta = cumulative && previous && !reset ? codexDiff(cumulative, previous) : cumulative;
    if (cumulative) session.previous = cumulative;
    const selected =
      usage.lastTokens && codexNonzero(usage.lastTokens)
        ? usage.lastTokens
        : delta || usage.tokens;
    const pending = session.pending;
    session.pending = [];
    if (duplicateId) return null;
    const compatible = pending.filter(
      (e) =>
        (!turnId || !e.turnId || e.turnId === turnId) &&
        (!requestId || !e.requestId || e.requestId === requestId)
    );
    if (compatible.some((e) => codexEqual(e.tokens, selected))) return null;
    if (!usage.lastTokens && compatible.length) {
      const covered = codexSum(compatible);
      if (CODEX_KEYS.every((k) => covered[k] <= selected[k])) {
        const remaining = codexDiff(selected, covered);
        return codexNonzero(remaining) ? remaining : null;
      }
    }
    return codexNonzero(selected) ? selected : null;
  }
  return { select };
}

function walkJsonl(dir, match) {
  const out = [];
  let entries;
  try {
    entries = fs.readdirSync(dir, { withFileTypes: true });
  } catch {
    return out;
  }
  for (const e of entries) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) { for (const f of walkJsonl(p, match)) out.push(f); }
    else if (e.isFile() && match(e.name, p)) out.push(p);
  }
  return out;
}

function totalOf(r) {
  // Some harnesses report reasoning separately; others include it in output.
  return r.input + r.cacheRead + r.cacheWrite + r.output + (r.reasoningSeparate ? r.reasoning : 0);
}

// JSON.parse gives every record its own copy of repeated strings (titles,
// models, paths). Re-share them on cache load so warm starts use roughly the
// memory of a fresh parse.
const INTERN_FIELDS = ["tool", "session", "title", "project", "workspace", "model"];
export function claudeRow(o) {
    if (o.type !== "assistant" || !o.message || !o.message.usage) return null;
    if (o.message.model === "<synthetic>") return null;
    const key = String(o.message.id) + ":" + String(o.requestId ?? o.requestRef);
    const u = o.message.usage;
    const model = o.message.model || "unknown";
    const input = u.input_tokens || 0;
    const cacheWrite = u.cache_creation_input_tokens || 0;
    const cacheRead = u.cache_read_input_tokens || 0;
    const output = u.output_tokens || 0;
    return {key, total: totalOf({input, cacheWrite, cacheRead, output})};
}
export function openCodeTotal(data) {
      if (!data || !data.tokens) return null;
      if (data.role !== undefined && data.role !== "assistant") return null;
      const t = data.tokens;
      const cache = t.cache || {};
      const input = t.input || 0;
      const output = t.output || 0;
      const reasoning = t.reasoning || 0;
      return totalOf({input, output, reasoning, reasoningSeparate:true,
        cacheRead:cache.read || 0, cacheWrite:cache.write || 0});
}
export {codexExtract, createCodexTracker, walkJsonl};
