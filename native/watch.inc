// Support duty uses employment bits (Iro, Noa, Ena), independent of who
// controls each seat. Rotating duty never takes a console away from a player.
enum { WATCH_SECONDS = 45 };
static bool on_watch(const App *a) {
    return a->watch && (unsigned)a->shift < 3 && (a->p.staff & (1 << a->shift));
}
