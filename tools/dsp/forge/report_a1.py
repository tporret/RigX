"""Out-of-fit A1 diagnostics for C2. No AB1 acceptance claims."""
from check_pair import solve, metrics
from reference import CASES
from valve_c2 import valve


def report():
    for rail, peak in [(250,16),(270,17.5)]:
        name = f"A1_{rail}"
        if name in CASES:
            raise ValueError("Diagnostic name already in use")
        CASES[name] = rail, rail, -peak, peak, 5000
        try:
            print(name, metrics([solve(name,i,valve) for i in range(1000)]))
        finally:
            del CASES[name]


if __name__ == "__main__":
    report()
