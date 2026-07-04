# Design decisions

Every non-obvious choice in FastBook, why it was made, and what a "more
real" version would do instead. This doc exists so a reader (including
future-me) doesn't have to reverse-engineer the reasoning from the code, and
so a decision doesn't get accidentally undone by someone who doesn't know
why it was made this way.

## Price is `int64_t`, never `float`/`double`

Binary floating point cannot exactly represent most decimal fractions —
`0.1 + 0.2 != 0.3` in IEEE 754. A matching engine compares prices for
equality and ordering constantly; if two prices a human would call
"identical" compare unequal due to rounding, an order that should match
silently doesn't, or matches at a corrupted price. Prices are represented as
a fixed-point integer (e.g. cents, or ticks) instead — see
[include/fastbook/types.hpp](../include/fastbook/types.hpp). This is a
correctness requirement, not a performance one: an `int64_t` comparison
isn't meaningfully faster than a `double` comparison on modern CPUs.

## `PriceLevel` uses `std::list<Order>`, not `std::vector<Order>`

Cancelling an order that is neither the front nor the back of its price
level's queue (the common case) is O(1) with a list — erasing a node never
moves any other node. The equivalent vector erase is O(n): every following
element shifts down. See
[include/fastbook/price_level.hpp](../include/fastbook/price_level.hpp).

**Naive vs. real:** `std::list` heap-allocates each node separately, so
walking the queue means chasing scattered pointers — bad for CPU cache
locality. Real low-latency books typically back an intrusive linked list
with a preallocated object pool instead, avoiding per-order heap allocation
entirely. Not done here; it's a concrete thing to benchmark and revisit, not
a correctness gap.

## Bids/asks are `std::map`, not `std::unordered_map`

`std::map<Price, PriceLevel, Comparator>` is a red-black tree: O(log n)
insert/erase, but `begin()` is always the best price — an O(1) peek. An
`unordered_map` gives O(1) average lookup by an *exact* price but no
ordering, so there'd be no cheap way to answer "what's the best bid?"
without scanning everything — and that's the operation the matching engine
does constantly.

**Naive vs. real:** since prices are bounded, discrete integer ticks, the
fastest production books often skip the tree entirely and index price
levels directly into an array by tick offset from a reference price — true
O(1), zero pointer chasing. Not implemented; a candidate optimization once
benchmarking justifies it.

## `OrderId -> location` side index for O(1) cancel

`cancelOrder(id)` in
[include/fastbook/order_book.hpp](../include/fastbook/order_book.hpp) does
one O(1) hash lookup into `locations_` (an
`unordered_map<OrderId, OrderLocation>`) to get a pre-saved
`(side, price, list-iterator)`, then an O(1) list erase via that iterator.
Neither `std::list` nor `std::map` gives you fast cancel-by-id on their own
— the side index is what makes it O(1); the list only gives O(1)
*removal-given-a-handle*, and the map only gives O(1) *removal-given-a-key*.
Both need something else to hand them the right handle/key in the first
place.

## Branching per side (`addOrder`/`cancelOrder`) vs. a template (`matchAgainst`)

`bids_` (`std::map<Price, PriceLevel, std::greater<Price>>`) and `asks_`
(`std::map<Price, PriceLevel>`, i.e. `std::less<Price>`) are two genuinely
distinct C++ types — a ternary or single variable can't point at "whichever
side" the way a dict-of-either would in Python/TypeScript, because the
compiler instantiates a different concrete type per comparator. `addOrder`
and `cancelOrder` solve this with explicit `if`/`else` branches (a couple of
duplicated lines per side); `matchAgainst` solves the identical underlying
problem with a template member function instead, since its body is a dozen
lines and duplicating that by hand would be worse than the two-line case.
Same problem, two legitimate C++ solutions depending on how much logic is
actually shared.

## Self-trade prevention: one mode ("cancel resting"), not several

Matching an incoming order against a resting order from the same `clientId`
is wash trading risk even if unintentional. When detected, the matching loop
in `matchAgainst` cancels the resting order and continues, rather than
matching it. Real venues typically offer several STP modes (cancel new,
cancel resting, cancel both, decrement both); only one is implemented here,
deliberately — building a policy system for modes we don't have a concrete
need for yet would be scope creep, not correctness.

## FOK: a read-only pre-check, not match-then-rollback

Fill-Or-Kill must either fill completely right now or touch nothing at all.
The matching loop has side effects (cancelling self-trades, shrinking
resting orders' quantities) that can't be cleanly undone once started, so
"try the match and roll back if it didn't fully fill" would require a whole
undo mechanism. Instead, `canFullyFill` walks the crossable levels read-only,
summing quantity available (excluding same-client quantity, since
self-trade prevention means that quantity would be cancelled, not matched —
see the "FOK pre-check excludes self-trade quantity" test in
[tests/test_order_types.cpp](../tests/test_order_types.cpp)) and only
runs the real, mutating match if the total already covers the request.

## Property tests: hand-rolled with `std::mt19937`, not a dedicated library

[tests/test_properties.cpp](../tests/test_properties.cpp) checks two
invariants — the book never crosses, and no order ever fills for more than
it requested — across 2,000 randomly generated orders each, using plain
`<random>` rather than a property-testing framework (e.g. RapidCheck). This
keeps the toolchain to just Catch2, at the cost of not getting automatic
shrinking (a real property-testing library, on failure, automatically finds
the *smallest* failing case; ours just reports whichever random iteration
failed). **The random seed is fixed** (`std::mt19937 rng(42)`), deliberately
not a real random source — a failing property test has to be reproducible
to be debuggable; a different seed every run could make a failure
un-repeatable.

## Replay: trade tape, not a full depth feed

[tools/replay_main.cpp](../tools/replay_main.cpp) and
[tools/benchmark_main.cpp](../tools/benchmark_main.cpp) replay real
Binance BTC/USDT trade executions
([data/](../data/)) as IOC orders against a synthetically seeded resting
book, because a full order-by-order depth feed (every add/cancel/modify,
which is what a "real" replay setup would use to reconstruct the actual
historical book) is generally paid or license-restricted — free public data
is almost always the trade tape (what executed), not the passive order flow
(what was resting and never traded). This means the *timing and sizes* fed
into the engine are real, but the *liquidity they're matched against* is our
own invention, seeded as a flat ladder around the first trade's price. This
is why only ~6% of the 20,000 replayed trades actually produced a match in
our own book — real prices drift outside a narrow hand-seeded band over
even a few seconds.

## Benchmark methodology

[tools/benchmark_main.cpp](../tools/benchmark_main.cpp) runs 15 independent
trials rather than reporting a single run, because a single latency number
carries no information about whether it's representative or a fluke — the
same reasoning as checking a model's accuracy across several random seeds
instead of trusting one. Percentiles are **nearest-rank**, not interpolated
(sufficient at the ~20,000-sample size used here). Per-order latency is
measured by calling `std::chrono::steady_clock::now()` immediately before
and after each `submitOrder` call inside the hot loop — this is itself a
measurement cost baked into every number reported (calling the clock ~20,000
times per trial isn't free), which a lower-overhead approach (a hardware
timestamp counter, or batched timing) would avoid. Flagged here rather than
hidden.
