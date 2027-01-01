# Compounding and rounding interest

## From recurrence to loop

A principal P earns `P×R÷100` each month at a monthly percentage rate R. To compare monthly settlement with rounding only at maturity, start two balances at the same principal.

```basic
"PRINCIPAL"?->P
"RATE %"?->R
"MONTHS"?->N
P->Q
0->I
While I<N
P×(1+R÷100)->P
RndFix(Q×(1+R÷100),2)->Q
I+1->I
WhileEnd
RndFix(P,2)◢
Q◢
```

## Comparing the balances

Enter `100`, `0.4` and `3`. After one month both balances are 100.4. After two months P is 100.8016 and Q is 100.80. After three, P is 101.2048064 and Q is 101.20. With a term of four months the two displays will be 101.61 and 101.60.

Use a nonnegative integer for the term. Zero skips the loop entirely. Replacing the inner `RndFix` with a display setting of `Fix 2` would keep the balances identical throughout.
