#Tests for client.py

import asyncio
import unittest

from client import BookClient, Level, Trade, parse_fields, parse_level, parse_trade


class Parsing(unittest.TestCase):
    def test_fields(self):
        self.assertEqual(parse_fields("ASK price=101 qty=30 orders=2"),
                         {"price": "101", "qty": "30", "orders": "2"})

    def test_fields_without_any(self):
        self.assertEqual(parse_fields("BOOK"), {})

    def test_level(self):
        self.assertEqual(parse_level("ASK price=101 qty=30 orders=2"), Level("ASK", 101, 30, 2))
        self.assertEqual(parse_level("BID price=99 qty=5 orders=1"), Level("BID", 99, 5, 1))

    def test_other_lines_are_not_levels(self):
        for line in ("BOOK", "SPREAD 2", "END", ""):
            self.assertIsNone(parse_level(line), line)

    def test_trade(self):
        self.assertEqual(parse_trade("TRADE time=14:03:59 qty=7 price=100"), Trade("14:03:59", 7, 100))
        self.assertIsNone(parse_trade("BOOK"))


class Talking(unittest.IsolatedAsyncioTestCase):
    async def start(self, replies: dict[str, str]) -> BookClient:
        # A fake server: sends WELCOME, then the text in `replies` for each command.
        async def serve(reader, writer):
            writer.write(b"WELCOME client=0\n")
            while command := (await reader.readline()).decode().strip():
                if command not in replies:
                    break
                writer.write(replies[command].encode())
            writer.close()

        server = await asyncio.start_server(serve, "127.0.0.1", 0)
        self.addCleanup(server.close)
        client = BookClient("127.0.0.1", server.sockets[0].getsockname()[1])
        await client.connect()
        self.addCleanup(lambda: client.writer.close())
        return client

    async def ask(self, client: BookClient, command: str) -> list[str]:
        return await asyncio.wait_for(client.ask(command), timeout=2)

    async def test_one_line_reply(self):
        client = await self.start({"buy 5 100": "ACK id=0 side=BUY qty=5 price=100\n"})
        self.assertEqual(await self.ask(client, "buy 5 100"), ["ACK id=0 side=BUY qty=5 price=100"])

    async def test_view_stops_at_end_and_leaves_end_out(self):
        client = await self.start({"view": "BOOK\nBID price=99 qty=5 orders=1\nEND\n"})
        self.assertEqual(await self.ask(client, "view"), ["BOOK", "BID price=99 qty=5 orders=1"])

    async def test_no_trades_yet(self):
        client = await self.start({"trades": "END\n"})
        self.assertEqual(await self.ask(client, "trades"), [])

    async def test_two_commands_in_a_row(self):
        client = await self.start({"view": "BOOK\nEND\n", "check 1": "ERR NOT_FOUND\n"})
        self.assertEqual(await self.ask(client, "view"), ["BOOK"])
        self.assertEqual(await self.ask(client, "check 1"), ["ERR NOT_FOUND"])
        self.assertEqual(await self.ask(client, "view"), ["BOOK"])

    async def test_error_to_a_multi_line_command(self):
        client = await self.start({"history x": "ERR INVALID_COMMAND\n"})
        self.assertEqual(await self.ask(client, "history x"), ["ERR INVALID_COMMAND"])

    async def test_fill_line_is_not_the_reply(self):
        fill = "FILL id=0 qty=3 price=100 remaining=2"
        client = await self.start({"check 0": f"{fill}\nERR NOT_FOUND\n"})
        self.assertEqual(await self.ask(client, "check 0"), ["ERR NOT_FOUND"])
        self.assertEqual(client.fills, [fill])

    async def test_two_commands_at_the_same_time(self):
        """The screen does this: the timer asks for the view while you press Enter."""
        client = await self.start({"view": "BOOK\nEND\n", "check 1": "ERR NOT_FOUND\n"})
        view, check = await asyncio.gather(self.ask(client, "view"), self.ask(client, "check 1"))
        self.assertEqual(view, ["BOOK"])
        self.assertEqual(check, ["ERR NOT_FOUND"])

    async def test_server_goes_away(self):
        client = await self.start({})
        with self.assertRaises(ConnectionError):
            await self.ask(client, "view")


if __name__ == "__main__":
    unittest.main()
