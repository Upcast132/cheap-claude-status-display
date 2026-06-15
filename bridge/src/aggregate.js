export function buildData({ usage, reset5h, official, now }) {
  const weeklyAvail = !!(official.available && official.weekly_reset_at);
  const limitAvail = !!(official.available && official.weekly_pct != null);
  return {
    generated_at: now.toISOString(),
    daily: usage.daily,
    weekly: usage.weekly,
    top_model: usage.top_model,
    sessions_today: usage.sessions_today,
    reset: {
      block5h: { ends_at: reset5h.available ? reset5h.ends_at : null, source: 'ccusage', available: !!reset5h.available },
      weekly: { ends_at: weeklyAvail ? official.weekly_reset_at : null, source: 'official', available: weeklyAvail },
    },
    limit: { weekly_pct: limitAvail ? official.weekly_pct : null, source: 'official', available: limitAvail },
  };
}
