#Tests for display.py
import asyncio
import unittest

from client import Level, Trade
from display import Display, book_text, tape_text, top_text

LEVELS = [Level("ASK", 103, 5, 1), Level("ASK", 102, 20, 2), Level("ASK", 101, 10, 1),
          Level("BID", 99, 10, 1), Level("BID", 98, 1, 1)]
TRADES = [Trade("14:00:01", 3, 100), Trade("14:00:02", 4, 101), Trade("14:00:03", 5, 99)]


def lines(text) -> list[str]:
    return text.plain.rstrip("\n").split("\n")


class Book(unittest.TestCase):
    def test_from_high_to_low(self):
        rows = lines(book_text(LEVELS, 3))
        self.assertEqual(len(rows), 6, rows)
        for row, expected in zip(rows, ("103", "102", "101", "spread 2", "99", "98")):
            self.assertIn(expected, row)

    def test_quantity_is_shown(self):
        self.assertEqual(lines(book_text(LEVELS, 3))[1].split()[:2], ["102", "20"])

    def test_keeps_the_levels_next_to_the_spread(self):
        rows = lines(book_text(LEVELS, 1))
        self.assertEqual(len(rows), 3, rows)
        for row, expected in zip(rows, ("101", "spread 2", "99")):
            self.assertIn(expected, row)

    def test_spread_stays_in_the_middle(self):
        """With 3 asks and room for 5, there are 2 empty lines above."""
        rows = lines(book_text(LEVELS, 5))
        self.assertEqual(rows[:2], ["", ""])
        self.assertIn("spread", rows[5])

    def test_bars(self):
        rows = lines(book_text(LEVELS, 3))
        bars = [row.count("█") for row in rows if "spread" not in row]   # quantities 5, 20, 10, 10, 1
        self.assertEqual(max(bars), bars[1])
        self.assertEqual(bars[2], bars[3])
        self.assertEqual(bars[2], bars[1] // 2)
        self.assertGreaterEqual(bars[4], 1, "a small level still needs a bar")

    def test_empty_book(self):
        self.assertIn("spread -", book_text([], 5).plain)

    def test_one_side_only(self):
        self.assertIn("spread -", book_text(LEVELS[:3], 5).plain)


class Tape(unittest.TestCase):
    def test_newest_first(self):
        rows = lines(tape_text(TRADES, 10))
        self.assertEqual([row.split()[0] for row in rows], ["14:00:03", "14:00:02", "14:00:01"])

    def test_arrows(self):
        """99 came after 101, so it went down. The first trade counts as up."""
        rows = lines(tape_text(TRADES, 10))
        self.assertEqual([row[-1] for row in rows], ["▼", "▲", "▲"])

    def test_only_as_many_as_fit(self):
        rows = lines(tape_text(TRADES, 2))
        self.assertEqual([row.split()[0] for row in rows], ["14:00:03", "14:00:02"])

    def test_empty(self):
        self.assertEqual(tape_text([], 10).plain, "")


class Top(unittest.TestCase):
    def test_values(self):
        text = top_text(LEVELS, TRADES).plain
        for expected in ("Last 99", "Best bid 99", "Best ask 101", "Trades 3"):
            self.assertIn(expected, text)

    def test_empty(self):
        text = top_text([], []).plain
        for expected in ("Last -", "Best bid -", "Best ask -", "Trades 0"):
            self.assertIn(expected, text)


class WholeScreen(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.replies = {"view": "BOOK\nASK price=101 qty=30 orders=2\nSPREAD 2\nBID price=99 qty=5 orders=1\nEND\n",
                        "trades": "TRADE time=14:03:59 qty=7 price=100\nEND\n",
                        "buy 5 99": "ACK id=7 side=BUY qty=5 price=99\n"}
        self.commands = []

        async def serve(reader, writer):
            self.connection = writer
            writer.write(b"WELCOME client=0\n")
            while command := (await reader.readline()).decode().strip():
                self.commands.append(command)
                writer.write(self.replies.get(command, "ERR INVALID_COMMAND\n").encode())
            writer.close()

        server = await asyncio.start_server(serve, "127.0.0.1", 0)
        self.addCleanup(server.close)
        self.app = Display("127.0.0.1", server.sockets[0].getsockname()[1])

    def shown(self, name: str) -> str:
        return str(self.app.query_one(name).content)

    async def wait_for(self, name: str, expected: str):
        for _ in range(60):
            if expected in self.shown(name):
                return
            await asyncio.sleep(0.05)
        self.fail(f"{name} never showed {expected!r}, it shows {self.shown(name)!r}")

    async def test_draws_by_itself(self):
        async with self.app.run_test(size=(120, 40)):
            await self.wait_for("#book", "101")
            await self.wait_for("#tape", "14:03:59")
            await self.wait_for("#top", "Last 100")

    async def test_updates_again(self):
        async with self.app.run_test(size=(120, 40)):
            await self.wait_for("#book", "101")
            self.replies["view"] = "BOOK\nASK price=777 qty=1 orders=1\nEND\n"
            await self.wait_for("#book", "777")

    async def test_typed_order(self):
        async with self.app.run_test(size=(120, 40)) as pilot:
            await self.wait_for("#book", "101")
            self.app.query_one("#command").focus()
            await pilot.press("b", "u", "y", "space", "5", "space", "9", "9", "enter")
            await self.wait_for("#reply", "ACK id=7")
            self.assertIn("buy 5 99", self.commands)
            self.assertEqual(self.app.query_one("#command").value, "", "the input line should be empty again")

    async def test_enter_on_an_empty_line(self):
        async with self.app.run_test(size=(120, 40)) as pilot:
            await self.wait_for("#book", "101")
            self.app.query_one("#command").focus()
            await pilot.press("enter")
            await asyncio.sleep(0.1)
            self.assertNotIn("", self.commands)
            self.assertTrue(self.app.is_running)

    async def test_fill_is_shown(self):
        async with self.app.run_test(size=(120, 40)):
            await self.wait_for("#book", "101")
            self.connection.write(b"FILL id=7 qty=2 price=99 remaining=3\n")
            await self.wait_for("#reply", "FILL id=7 qty=2")

    async def test_server_goes_away(self):
        """The app has to end with a message, not with an error."""
        async with self.app.run_test(size=(120, 40)):
            await self.wait_for("#book", "101")
            self.connection.close()
            for _ in range(60):
                if not self.app.is_running or self.app._exit:
                    return
                await asyncio.sleep(0.05)
            self.fail("the app still runs although the server is gone")


if __name__ == "__main__":
    unittest.main()
