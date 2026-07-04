# Data

`BTCUSDT-trades-sample.csv` — the first 20,000 rows of real BTC/USDT trades on
Binance spot, from `2024-01-01`. Source: Binance's public historical data
archive, freely downloadable with no API key or login:

https://data.binance.vision/data/spot/daily/trades/BTCUSDT/BTCUSDT-trades-2024-01-01.zip

To get a longer/different day, download and unzip a file from that archive
(swap the date in the URL) and point `fastbook_replay` at the resulting CSV.

Columns (no header row): `trade_id, price, quantity, quote_quantity,
time_ms, is_buyer_maker, is_best_match`.

This is a **trade tape** (every execution that happened), not a full
order-by-order depth feed (every add/cancel/modify). Free public data
generally only gives you the former — full depth-message data is typically
paid/licensed (e.g. LOBSTER, direct exchange feeds). See
[tools/replay_main.cpp](../tools/replay_main.cpp) for how we use it anyway.
