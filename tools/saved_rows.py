from additional_banks import browser
for name,n in [('opn1-2.0.1',128),('mini-grain',16),('gabberkix-1.1.0',16)]:
 rows=[('Bank '+str(i//32+1) if n==128 else 'Saved kicks' if name.startswith('gabber') else 'Saved presets',f'Slot {i%32+1:02}',i) for i in range(n)]
 browser(name,rows,False)
