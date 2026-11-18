import json, sys
R = {}
def add(name, layers, peak, **kw):
    i = sum(1 for k in R if k.rsplit('_', 1)[0] == name)
    d = {'layers': layers, 'peak_db': 20 * __import__('math').log10(peak)}; d.update(kw); R[f'{name}_{i}'] = d
L = lambda src, **kw: dict(src=src, **kw)
IS = 'impact-sounds/'; RPG = 'rpg-audio/'; UI = 'ui-audio/'
for k in range(5):
    add('hit_flesh', [L(f'{IS}impactPunch_heavy_00{k}.ogg')], 0.9, maxlen=0.45, fade=0.08)
    add('hit_metal', [L(f'{IS}impactMetal_heavy_00{k}.ogg')], 0.9, maxlen=0.5, fade=0.05)
    add('hit_automaton', [L(f'{IS}impactPlate_heavy_00{k}.ogg'), L(f'{IS}impactPunch_medium_00{k}.ogg', gain_db=-8)], 0.9, maxlen=0.55, fade=0.1)
    add('step_cobble', [L(f'{IS}footstep_concrete_00{k}.ogg')], 0.5, maxlen=0.2, fade=0.03)
    add('step_grass', [L(f'{IS}footstep_grass_00{k}.ogg')], 0.4, maxlen=0.3, fade=0.08)
    add('step_grate', [L(f'{IS}footstep_concrete_00{k}.ogg'), L(f'{IS}impactPlate_light_00{(k+2)%5}.ogg', gain_db=-7)], 0.5, maxlen=0.35, fade=0.12)
    add('step_automaton', [L(f'{IS}footstep_concrete_00{(k+1)%5}.ogg', pitch=0.75), L(f'{IS}impactPlate_light_00{k}.ogg', pitch=0.7, gain_db=-5)], 0.6, maxlen=0.4, fade=0.12)
for k, f in enumerate(['swish-10', 'swish-11', 'swish-12']): add('swing1', [L(f'swishes/{f}.wav', pitch=0.9)], 0.55)
for k, f in enumerate(['swish-1', 'swish-6', 'swish-9']): add('swing2', [L(f'swishes/{f}.wav', pitch=0.82)], 0.63)
for k, f in enumerate(['swish-3', 'swish-7', 'swish-8']): add('swing3', [L(f'swishes/{f}.wav', pitch=0.75)], 0.71)
for f in ['swish-13', 'swish-5', 'swish-2', 'swish-4']: add('swing_sabre', [L(f'swishes/{f}.wav', pitch=0.95)], 0.5)
for p in [0.88, 0.96, 1.04, 0.92]: add('swing_staff', [L('melee/melee_sound.wav', pitch=p)], 0.55, trim_db=-24, maxlen=0.3, fade=0.12)
for f, p in [('swish-3', 0.68), ('swish-7', 0.65), ('swish-8', 0.7), ('swish-9', 0.66)]: add('swing_cleaver', [L(f'swishes/{f}.wav', pitch=p)], 0.6)
for k in range(4):
    add('shield_bash', [L(f'{IS}impactPlate_medium_00{k}.ogg'), L(f'{IS}impactSoft_heavy_00{(k+1)%5}.ogg', gain_db=-3)], 0.9, maxlen=0.5, fade=0.12)
for k in range(3):
    add('land', [L(f'{IS}impactSoft_heavy_00{k}.ogg'), L(f'{IS}footstep_concrete_00{k+2}.ogg', gain_db=-6)], 0.9, maxlen=0.4, fade=0.1)
    add('dodge', [L('swishes/swish-4.wav', pitch=0.8 + 0.05 * k), L(f'{RPG}cloth{k+1}.ogg', gain_db=-5)], 0.65, maxlen=0.3, fade=0.1)
for t in [0.12, 0.82, 1.52, 2.24, 2.94]:
    add('rifle_shot', [L('kurtguns/Black_Powder.wav', start=t, end=t + 0.62)], 0.8, highpass=50.0, maxlen=0.6, fade=0.2)
add('grenade_blast', [L('bangs/cannon_02.ogg'), L('misc/NenadSimic_-_Muffled_Distant_Explosion.wav', gain_db=-2, end=2.2)], 0.95, maxlen=2.0, fade=0.5)
add('grenade_blast', [L('bangs/cannon_01.ogg'), L('misc/NenadSimic_-_Muffled_Distant_Explosion.wav', pitch=0.9, gain_db=-2, end=2.2)], 0.95, maxlen=2.0, fade=0.5)
add('grenade_blast', [L('bangs/cannon_04.ogg'), L('misc/NenadSimic_-_Muffled_Distant_Explosion.wav', pitch=0.95, gain_db=-2, end=2.2)], 0.95, maxlen=2.0, fade=0.5)
for f in ['switch22', 'switch26', 'switch27']: add('ui_skill', [L(f'{UI}{f}.ogg')], 0.35, maxlen=0.2)
for f in ['switch20', 'switch21', 'switch24']: add('ui_denied', [L(f'{UI}{f}.ogg', pitch=0.85)], 0.4, maxlen=0.25)
for f in ['switch13', 'switch14', 'switch12']: add('ui_target', [L(f'{UI}{f}.ogg')], 0.25)
for f in ['switch16', 'switch31', 'switch23']: add('ui_panel_open', [L(f'{UI}{f}.ogg', pitch=1.05)], 0.3, maxlen=0.25)
for f in ['switch18', 'switch32', 'switch30']: add('ui_panel_close', [L(f'{UI}{f}.ogg', pitch=0.92)], 0.3, maxlen=0.25)
for k, p in [(1, 0.7), (2, 0.75), (3, 0.65)]: add('amb_clank', [L(f'{RPG}metalPot{k}.ogg', pitch=p)], 0.7, highpass=60.0, maxlen=1.6, fade=0.4)
json.dump(R, open(sys.argv[1], 'w'), indent=1)
print(len(R), 'files')
