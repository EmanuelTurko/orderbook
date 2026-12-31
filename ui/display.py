import sys

from textual.app import App
from textual.containers import Horizontal
from textual.widgets import Input, Static
from textual_plotext import PlotextPlot
from client import BookClient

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

if __name__ == "__main__":
    if len(sys.argv) == 2:
        port = int(sys.argv[1])
    else: port = 4000
    display = Display("127.0.0.1",port)
    display.run()

