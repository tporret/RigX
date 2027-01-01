"""Generate UniVibe.h fractional-delay taps using constrained weighted least squares."""
import math


def kernel(n, delay, limit):
    # Weighted cosine products on a uniform grid. The three constraints
    # reproduce constant, ramp and quadratic input exactly at the target time.
    def correlation(x):
        return sum(math.cos(limit*i*x/512) / (0.01+(limit*i/512)**2)**2
                   for i in range(1,513))/512

    corr = {x:correlation(x) for i in range(n) for x in (i,i-delay)}
    matrix = [[corr[abs(i-j)] for j in range(n)] +
              [1,i,i*i,corr[i-delay]] for i in range(n)]
    matrix.extend([[1]*n+[0,0,0,1],
                   list(range(n))+[0,0,0,delay],
                   [i*i for i in range(n)]+[0,0,0,delay*delay]])
    for i in range(n+3):
        pivot = matrix[i][i]
        matrix[i] = [value/pivot for value in matrix[i]]
        for j in range(n+3):
            if j!=i:
                matrix[j] = [x-matrix[j][i]*y for x,y in zip(matrix[j],matrix[i])]
    taps = [row[-1] for row in matrix[:n]]
    for degree in range(3):
        error = sum(x*i**degree for i,x in enumerate(taps))-delay**degree
        if abs(error)>1e-9:
            raise ValueError("Moment constraint failed")
    return taps


if __name__=="__main__":
    for end in (.76,.70):
        print("    {")
        for delay in (.75,.5,.25):
            taps = kernel(10,delay,end*math.pi)
            print("        {"+", ".join(f"{v:.15g}" for v in taps)+"},")
        print("    },")
