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

