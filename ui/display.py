import sys

from rich.text import Text
from textual.app import App
from textual.containers import Horizontal
from textual.widgets import Input, Static
from textual_plotext import PlotextPlot
from client import BookClient, parse_level,parse_trade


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

def tape_text(trades,room:int) -> Text:
    before = 0
    rows = []
    for trade in trades:
        up = trade.price >= before
        before = trade.price
        rows.append((trade,up))
    rows = rows[-room:]

    text : Text = Text()
    for trade,up in reversed(rows):
        is_green = "green" if up else "red"
        is_up_arrow = "▲" if up else "▼"
        text.append(f"{trade.time} {trade.qty} @ {trade.price} {is_up_arrow}\n",is_green)
    return text

def top_text(levels,trades) -> Text:
    if trades:
        last = trades[-1].price
    else: last = "-"

    best_ask = "-"
    for level in reversed(levels):
        if level.side == "ASK":
            best_ask = level.price
            break

    best_bid = "-"
    for level in levels:
        if level.side == "BID":
            best_bid = level.price
            break
    return Text(f"Last {last}    Best bid {best_bid}    Best ask {best_ask}    Trades {len(trades)}\n")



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
        if not lines:
            return
        levels = []
        for line in lines:
            level = parse_level(line)
            if level:
                levels.append(level)
        room = (self.query_one("#book").content_size.height - 1) // 2
        self.query_one("#book", Static).update(book_text(levels,room))

        lines = await self.ask("trades")
        trades = []
        for line in lines:
            trade = parse_trade(line)
            if trade:
                trades.append(trade)

        room = self.query_one("#tape").content_size.height
        self.query_one("#tape",Static).update(tape_text(trades,room))
        self.query_one("#top",Static).update(top_text(levels,trades))
        self.draw_chart(trades)
        if self.client.fills:
            self.query_one("#reply",Static).update(self.client.fills[-1])
            self.client.fills.clear()

    def draw_chart(self,trades) -> None:
        prices = [trade.price for trade in trades]
        prices = prices[-150:]


        chart = self.query_one("#chart",PlotextPlot)
        chart.plt.clear_figure()
        if prices:
            chart.plt.ylim(min(prices)-1, max(prices)+1)
            chart.plt.xticks([])
            chart.plt.plot(prices, marker="braille")
        chart.refresh()



if __name__ == "__main__":
    if len(sys.argv) == 2:
        p = int(sys.argv[1])
    else: p = 4000
    display = Display("127.0.0.1",p)
    display.run()
