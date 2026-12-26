"""Lets the game's own loops run inside a web page.

The game waits for each frame with clock.tick().  A web page cannot wait like
that without freezing, so every function that reaches a tick is turned into an
async one, and every call to it is awaited.  The game's file is not changed.
"""
import ast

# pygame's event reader is replaced by the game's get_events, which can open the settings menu
ALIASES = {"pygame.event.get": "get_events"}


def dotted(node):
    if isinstance(node, ast.Attribute):
        base = dotted(node.value)
        return base and f"{base}.{node.attr}"
    return node.id if isinstance(node, ast.Name) else None


def is_tick(call):
    return dotted(call.func) == "clock.tick"


class Calls(ast.NodeVisitor):
    """The names one function calls, not counting the functions defined inside it."""
    def __init__(self):
        self.names, self.ticks = set(), False

    def visit_Call(self, node):
        name = dotted(node.func)
        if is_tick(node):
            self.ticks = True
        elif name:
            self.names.add(ALIASES.get(name, name))
        self.generic_visit(node)

    def visit_FunctionDef(self, node):
        pass

    visit_ClassDef = visit_FunctionDef


def waiting_functions(tree):
    calls = {}
    for node in ast.walk(tree):
        if isinstance(node, ast.FunctionDef):
            found = Calls()
            for line in node.body:
                found.visit(line)
            calls.setdefault(node.name, []).append(found)
    waiting = {name for name, found in calls.items() if any(f.ticks for f in found)}
    while True:
        more = {name for name, found in calls.items() if any(f.names & waiting for f in found)} - waiting
        if not more:
            return waiting
        waiting |= more


class Rewrite(ast.NodeTransformer):
    def __init__(self, waiting):
        self.waiting = waiting
        self.problems = []

    def visit_Call(self, node):
        self.generic_visit(node)
        name = dotted(node.func)
        if is_tick(node):
            node.func = ast.Name("__tick__", ast.Load())
            return ast.Await(node)
        if name and ALIASES.get(name, name) in self.waiting:
            return ast.Await(node)
        return node

    def visit_FunctionDef(self, node):
        self.generic_visit(node)
        if node.name not in self.waiting:
            return node
        return ast.AsyncFunctionDef(**{field: getattr(node, field, None) for field in node._fields})

    def visit_Lambda(self, node):
        self.generic_visit(node)
        if any(isinstance(n, ast.Await) for n in ast.walk(node)):
            self.problems.append(f"line {node.lineno}: a lambda would have to wait")
        return node


def convert(source, filename):
    tree = ast.parse(source, filename)
    rewrite = Rewrite(waiting_functions(tree))
    tree = rewrite.visit(tree)
    ast.fix_missing_locations(tree)
    if rewrite.problems:
        raise SyntaxError("; ".join(rewrite.problems))
    return compile(tree, filename, "exec", flags=ast.PyCF_ALLOW_TOP_LEVEL_AWAIT)
