# Height rule

How deep below the lower anchor the walker, a leash fall and a backup fall reach,
at distance d along a line of length L. With u = d/L and g = 4u(1−u):

```
walk   = s · L · f(g, 0.3)
leash  = walk + 4.4
backup = walk + 4.4 + (b0 + b1·L) · f(g, 1.5)

f(g, k) = g (1 + k) / (1 + k g)      (1 at mid-span, 0 at the anchors)
```

One row per rigging band:

| L from | Rigging              | s      | b0    | b1      |
|--------|----------------------|--------|-------|---------|
| 0 m    | pinktube             | 0.0978 | −0.81 | 0.0376  |
| 50 m   | nylon, type-X        | 0.0906 | −0.52 | 0.0485  |
| 70 m   | joker 30/32, 60/63   | 0.0762 | 4.82  | 0.0162  |
| 160 m  | y2k 50/53 + 30 joker | 0.0589 | 7.56  | 0.0085  |
| 250 m  | y2k 50/53            | 0.0550 | 10.58 | 0.0033  |
| 700 m  | y2k 50/53            | 0.0551 | 14.85 | −0.0035 |

The walker depth is the leash ring and the falls are the feet (harness + 1.1 m
legs). The search adds `walk_clearance_m` on top of the walker. The required
drop at the midpoint is the backup depth at mid-span.

## How it was found

Each length from 30 m to 3 km was simulated with hlsimii (`tools/length_sweep.py`
there), rigged as in the table and tensioned to
T = 1.313 kN + 1.869 kN/km · L (1.5 kN at 100 m, 7 kN at 3 km). Backups are
Green Mamba on pinktube, nylon and the 60/63 joker pieces, solid on the 30/32 joker pieces, and y2k on y2k.
An 89 kg slackliner fell from 15 positions along the line, with the segment at
the fall position breaking for the backup fall. 555 runs in total.

The walking depth is close to a constant fraction of L within each rigging band,
with a profile a bit fuller than a parabola. A leash fall adds a nearly
constant 3.3 m of harness drop. A backup fall adds a bump on top of that which
peaks at mid-span and grows with segment size. The coefficients are a least
squares fit to all points more than 10 m from the anchors; errors are 0.1–0.9 m
(RMS) below 700 m and about 1.5 m (under 1 % of L) above.

The rule only holds for this rigging and tension. Refit it if either changes.

![Height needed vs. length](height_rule_sweep.png)

![Rule vs. simulation](height_rule_examples.png)
