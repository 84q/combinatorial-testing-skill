# Orthogonal array data

Each catalog file has the `.oa` extension. Its first data line lists the number
of levels in each column. Each following data line is one row of space-separated,
zero-based level indices. Blank lines and comments starting at a whitespace
boundary with `#` are allowed. A catalog column has at least two levels.

The CLI filters tables by their declared levels before scanning rows. It counts
rows to order the matching tables, then loads and validates each selected
candidate before trying its assignments. Validation checks that every declared
level appears equally often in its column and that every possible pair of
levels appears equally often for each pair of columns. A factor with a single
level is held constant. Projecting a table onto fewer factors can produce
repeated rows. Keeping those rows preserves balance.

| Table | Columns | Construction |
| --- | --- | --- |
| L4 | 3 factors at 2 levels | Dot products of all vectors in dimension 2 over integers modulo 2 with one normalized representative of each nonzero vector direction. |
| L8 | 7 factors at 2 levels | The same construction in dimension 3 modulo 2. |
| L9 | 4 factors at 3 levels | The same construction in dimension 2 modulo 3. |
| L16 | 15 factors at 2 levels | The same construction in dimension 4 modulo 2. |
| L18 | 1 factor at 2 levels, 7 at 3 levels | Six blocks of three rows, constructed as described below. |
| L27 | 13 factors at 3 levels | The dot-product construction in dimension 3 modulo 3. |

For the dot-product tables, normalize each direction so its first nonzero
coordinate is 1. Any two distinct representatives are linearly independent,
so every pair of coordinates in their dot-product columns has the same number
of preimages. Rows and direction representatives are in lexicographic order.

For L18, index the six blocks by the two-level factor and the first three-level
factor. In each block use the first row's six remaining entries as offsets.
Add each of 0, 1 and 2 modulo 3 to every offset to obtain the three rows.
For every pair of offset columns their differences across the six blocks take
each residue twice. Translation makes each remaining column balanced within
each block and gives every pair of remaining columns equal frequency.
