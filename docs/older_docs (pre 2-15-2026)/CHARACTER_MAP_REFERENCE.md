# Character Mapping Quick Reference
## en_US-joe-medium Text Mode

### Lowercase Letters (a-z)
```
a:14  b:15  c:16  d:17  e:18  f:19  g:??  h:20  i:21  j:22
k:23  l:24  m:25  n:26  o:27  p:28  q:29  r:30  s:31  t:32
u:33  v:34  w:35  x:36  y:37  z:38
```
**Note**: 'g' is missing from lowercase ASCII - uses IPA ɡ (ID 66) instead

### Numbers (0-9)
```
0:130  1:131  2:132  3:133  4:134  5:135  6:136  7:137  8:138  9:139
```

### Punctuation
```
Space:3   !:4   ':5   (:6   ):7   ,:8   -:9   .:10   ::11   ;:12   ?:13   ":150
```

### Special Tokens
```
PAD:0   BOS:1   EOS:2   SPACE:3   #:149
```

### Example Sequences

**"hello"** → `[1, 20, 18, 24, 24, 27, 2]`
```
^ h  e  l  l  o  $
1 20 18 24 24 27 2
```

**"hello world"** → `[1, 20, 18, 24, 24, 27, 3, 35, 27, 30, 24, 17, 2]`
```
^ h  e  l  l  o  SP w  o  r  l  d  $
1 20 18 24 24 27 3  35 27 30 24 17 2
```

**"hi!"** → `[1, 20, 21, 4, 2]`
```
^ h  i  !  $
1 20 21 4  2
```
