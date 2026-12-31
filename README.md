# Order book

[![CI](https://github.com/EmanuelTurko/orderbook/actions/workflows/ci.yml/badge.svg)](https://github.com/EmanuelTurko/orderbook/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![LinkedIn](https://img.shields.io/badge/LinkedIn-Emanuel_Turko-0A66C2)](https://www.linkedin.com/in/emanuelturko)

An order book is the part of a stock exchange where the orders wait. Somebody wants to buy 5 shares at 100, somebody else wants to sell 3 at 101, and the book keeps everyone in line until two of them agree on a price. Then it makes the trade.

The server is written in C++20 on top of Linux sockets, no networking library needed. You connect to it, type `buy 5 100`, and you're trading. You can also just watch through `demo.sh`:

![The order book on the left, the price in the middle, the latest trades on the right](docs/demo.gif)

Red are the people selling, green are the people buying, and the line is the price of the last 150 trades. This screen is a small Python program that talks to the server like any other client. The prices move because a bot is connected twice: one half of it only buys, the other half only sells, and the price they agree on is pseudo-random.

## Try it

You need Ubuntu 24.04 or newer, WSL is fine. This is all it takes to see the demo:

```bash
git clone https://github.com/EmanuelTurko/orderbook    # or git@github.com:EmanuelTurko/orderbook.git
cd orderbook
./demo.sh
```

If CMake, GCC or Python are missing, it installs them first, so it may ask for your password. On another Linux, install CMake 3.25, GCC 13, Python 3 and `nc` yourself. Ctrl+Q closes the demo.

There are two more:

```
./book.sh      # only the server and you, in a plain terminal
./bench.sh     # how fast the book is
```

`demo.sh` and `book.sh` use port 4000, unless you give them another one: `./demo.sh 4001`.

With `book.sh` you can open a second terminal, run `nc localhost 4000`, and play both sides:

```
first terminal                              second terminal

sell 5 100
ACK id=0 side=SELL qty=5 price=100
                                            buy 3 100
                                            FILLED id=1 qty=3 avg=100.00
FILL id=0 qty=3 price=100 remaining=2
```

The first one didn't ask for that last line. When your order is waiting and somebody trades with it, the server tells you right away.

## Commands

| Command | What it does |
|---|---|
| `buy 5 100`, `sell 5 100` | 5 shares at 100 or better. What doesn't trade now waits in the book |
| `buy 5 100 ioc` | the same, but what doesn't trade now is cancelled |
| `buy 5 market` | 5 shares at whatever they cost right now |
| `modify 7 3 101` | change order 7 to 3 shares at 101 |
| `cancel 7` | take order 7 out |
| `check 7` | what's left of order 7 |
| `mine` | all my orders that are still waiting |
| `history` | all my trades |
| `view` | the whole book |
| `trades` | the latest trades of everyone, up to 10,000 |

Some rules, borrowed from real exchanges: the best price goes first, and at the same price whoever came first. If you lower the quantity of your order you keep your place in line, with any other change you go to the back. You can't touch somebody else's orders, and your own orders never trade with each other.

## What happens inside

```
client 0 --> thread 0 --+
                        |
client 1 --> thread 1 --+--> queue --> engine thread --> book
                        |                    |
client 2 --> thread 2 --+                    +--> answers to the clients
```

Every client gets its own thread, but that thread only reads lines and puts them into a queue. At the other end there's one engine thread that takes them out one by one, and nobody else ever touches the book.

Before that, all the client threads worked on the book directly and took turns with a mutex. It worked, but a `FILL` could overtake the `ACK` of the same order. Now everything has one order, the one in the queue, and the book doesn't need a lock at all.

One bad client also can't stop the others. If somebody stops reading their answers, the server waits 200 ms for them and then throws them out.

In the book itself, both sides are a `std::map` from the price to a list of the orders waiting there, oldest first. So the best price is always at the front. A second map remembers where each order sits, so `cancel 7` doesn't have to search for it.

## Where things are

```
src/book       the orders and the matching
src/engine     the queue and the engine thread
src/network    sockets
src/server     the commands and the connected clients
bot            the bot
ui             the Python client and the screen
benchmark      what bench.sh runs
scripts        installs what's missing, for the three .sh files
tests          the C++ tests
```

## How fast is it

| orders | first version | now | a typical order | the slowest 1% take over |
|---|---|---|---|---|
| 10,000 | 107,321 / s | 5,311,851 / s | 0.12 µs | 1.09 µs |
| 50,000 | 15,348 / s | 6,516,979 / s | 0.12 µs | 0.69 µs |
| 100,000 | 7,018 / s | 6,856,098 / s | 0.12 µs | 0.66 µs |

That's only the book, without the network, with random orders on my laptop (i7-12650H, WSL2).

The first version kept all orders in one big hash map and looked at every single one of them to find the best price. With a few orders you don't notice. With 100,000 it's about 980 times slower than keeping them sorted.

On the network side, one line made the biggest difference: `TCP_NODELAY`. Linux likes to hold back a small message for a moment, in case there's more to send with it. For a server that sends lots of tiny answers that's terrible. 300 rounds of the bot took 5.9 seconds before and 45 ms after.

## Tests

There are 132 tests for the C++ side and 32 for the Python side. GitHub runs them on every push, the C++ ones with GCC, with Clang, and once more with ThreadSanitizer, which complains when two threads touch the same thing at the same time. It did find one: `cancel` looked for the order first and locked the book afterwards.

```
cmake -B build && cmake --build build -j
./build/OB_TESTS
```

The tests and the `.sh` scripts were written with AI help.

## What's missing

- There's only one stock, and nothing is saved. Stop the server and the book is gone.
- If you disconnect, your orders stay.
- The engine thread also sends all the answers. That keeps them in the right order for free, but sending is slow compared to matching.
