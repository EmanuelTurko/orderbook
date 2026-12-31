import sys

from rich.text import Text
from textual.app import App
from textual.containers import Horizontal
from textual.widgets import Input, Static
from textual_plotext import PlotextPlot
from client import BookClient, parse_level

def book_text(levels, room:int) -> Text:
    asks = []
    bids = []
    for l in levels:
        if l.side == "ASK":
            asks.append(l)
        else:
            bids.append(l)
    asks =  asks[-room:]
    bids = bids[:room]
    biggest = max((level.qty for level in asks+bids),default=0)
    text = Text('\n' * (room-len(asks)))

    for ask in asks:
        mul = max(1,14 * ask.qty // biggest)
        line = f"{ask.price:>6} {ask.qty:>4} {'█' * mul}\n"
        text.append(line,"red")
    if not asks or not bids:
        spread = '-'
    else: spread = asks[-1].price - bids[0].price
    text.append(f"spread {spread}\n")
    for bid in bids:
        mul = max(1,14 * bid.qty // biggest)
        line = f"{bid.price:>6} {bid.qty:>4} {'█' * mul}\n"
        text.append(line,"green")
    return text

class Display(App):
    CSS = """
        #top { height: 3; padding: 1 2; background: #131a22; }
        #book { width: 38; }
        #tape { width: 32; }
        #book, #chart, #tape { height: 1fr; border: round #33475b; }
        #reply { height: 1; padding: 0 2; }
        """

    def __init__(self, host:str, port:int):
        super().__init__()
        self.client = BookClient(host,port)

    def compose(self):
        yield Static(id="top")
        with Horizontal():
            yield Static(id="book")
            yield PlotextPlot(id="chart")
            yield Static(id="tape")
        yield Static("Type an order and press Enter",id="reply")
        yield Input(placeholder="buy 10 100",id="command")

    async def on_mount(self) -> None:
        try:
            await self.client.connect()
        except OSError:
            self.exit(message="Cant connect. Is this server running?")
            return
        self.query_one("#command").focus()
        self.set_interval(.5,self.update_screen)

    async def ask(self, command: str) -> list[str]:
        try:
            return await self.client.ask(command)
        except (ConnectionError,OSError):
            self.exit(message="Connection lost.")
            return []

    async def on_input_submitted(self,event) -> None:
        text = event.value.strip()
        self.query_one("#command",Input).clear()
        if not text:
            return
        lines = await self.ask(text)
        self.query_one("#reply", Static).update(" ".join(lines))

    async def update_screen(self) -> None:
        lines = await self.ask("view")
        levels = []
        for line in lines:
            level = parse_level(line)
            if level:
                levels.append(level)
        room = (self.query_one("#book").content_size.height - 1) // 2
        self.query_one("#book", Static).update(book_text(levels,room))

if __name__ == "__main__":
    if len(sys.argv) == 2:
        p = int(sys.argv[1])
    else: p = 4000
    display = Display("127.0.0.1",p)
    display.run()
