from additional_banks import browser
browser('tribe-0.3-beta',[(f'Clip bank {i//16+1}',f'Clip {i+1:02}',i) for i in range(64)],True)
