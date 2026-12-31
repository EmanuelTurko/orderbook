import asyncio
from dataclasses import dataclass

@dataclass
class Level:
    side: str
    price: int
    qty: int
    orders: int

@dataclass
class Trade:
    time: str
    qty: int
    price: int

def parse_fields(line:str) -> dict[str,str]:
    fields = dict()
    words = line.split()
    for word in words:
        if "=" not in word:
            continue
        key,value = word.split("=")
        fields[key] = value
    return fields

def parse_level(line:str) -> Level | None:
    if not line.startswith(("ASK ","BID ")):
        return None
    fields = parse_fields(line)
    return Level(line[:3],int(fields["price"]),int(fields["qty"]),int(fields["orders"]))

def parse_trade(line:str) -> Trade|None:
    if not line.startswith("TRADE "):
        return None
    fields = parse_fields(line)
    return Trade(fields["time"],int(fields["qty"]),int(fields["price"]))

class BookClient:
    def __init__(self, host: str, port: int):
        self.host = host
        self.port = port
        self.fills: list[str] = []
        self.lock = asyncio.Lock()
        self.reader: asyncio.StreamReader
        self.writer: asyncio.StreamWriter

    async def connect(self) -> None:
        self.reader, self.writer = await asyncio.open_connection(self.host, self.port)
        await self.read_line()

    async def read_line(self) -> str:
        while True:
            rv = await self.reader.readline()
            if rv == b"": # empty piece of bytes similar to if (bytes == 0) in c++
                raise ConnectionError("server closed the connection")

            line = rv.decode().rstrip()
            if line.startswith("FILL "):
                self.fills.append(line)
            else: return line

    async def ask(self,command:str) -> list[str]:
        async with self.lock: # same as std::scoped_lock(mtx) in c++
            self.writer.write((command+'\n').encode())
            await self.writer.drain()
            lines = []
            while True:
                line = await self.read_line()
                if not command.startswith(("view","trades","mine","history")) or line.startswith("ERR"):
                    return [line]
                if line == "END":
                    return lines
                lines.append(line)




