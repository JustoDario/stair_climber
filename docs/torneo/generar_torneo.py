#!/usr/bin/env python3
"""Generate controller_tournament.pdf, the 3-page summary of the controller tournament rules.

English edition of spanish/torneo_controllers.pdf (17-Dec-2026, made with ReportLab; its script is not in the
repo). The full rules are controllers/TORNEO.md: if they change, update this summary and re-run. HTML printed to
PDF with Google Chrome (headless).

Usage: python3 docs/torneo/generar_torneo.py
Output: docs/torneo/controller_tournament.pdf
"""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_PDF = os.path.join(HERE, 'controller_tournament.pdf')

BODY = '''
<h1>Calleja controller tournament</h1>
<div class="subt">Stair climb and autonomy · rules, metrics and how to take part · 17-Dec-2026</div>
<div class="box"><b>The idea.</b> Once the URDF is calibrated against the real robot (today), everyone, with their
AI agent and their simulation, develops their own version of the staircase controller. Everyone is measured with
the same evaluator and the same tests. At the end we keep the best one of each category. Nobody replaces anyone
else's work: each version lives in its own folder, and the Pi only builds the selected one.<br>
<b>What to do:</b> give your agent the repo file <code>controllers/TORNEO.md</code> (the full rules; this PDF is the
summary) and tell it to work only in <code>controllers/&lt;your name&gt;/</code>.</div>

<h2>1. Schedule</h2>
<table><tr><th style="width:22%">Date</th><th>What</th></tr>
<tr><td>17-Dec</td><td>Calibration of the real robot and the URDF. <b>Frozen model: commit 2649e04, model
b939848</b>: every evaluation uses that model. Starting point: the reference scores <b>39.3 / 100</b> on the
official battery (it climbs 3 steps in everything except μ 0.5).</td></tr>
<tr><td>17 to 19-Dec</td><td>Development. Evaluate with <code>evaluar.py</code>: quick battery while iterating and
official before submitting.</td></tr>
<tr><td>19-Dec, 23:59</td><td>Submission deadline (PR to main, section 7).</td></tr>
<tr><td>20-Dec, morning</td><td>The referee (Justo) reruns the official battery of every candidate on a single
machine and with the same commit.</td></tr>
<tr><td>20-Dec, afternoon</td><td>The best 2 of each category are tested on the real staircase. <b>The real robot
decides.</b> The winner is built on the Pi.</td></tr>
<tr><td>21-Dec</td><td>Demo.</td></tr></table>

<h2>2. Two categories, two winners</h2>
<table><tr><th style="width:16%">Category</th><th style="width:16%">Test</th><th>What the controller has to do</th></tr>
<tr><td><b>subida</b> (climb)</td><td>Test 1 (20 %)</td><td>From 20 cm from the first riser, facing the staircase:
climb Lab III steps (179/178/178 mm). Steps, ≤ 1 min per step and stability are scored. Up to 3 steps.</td></tr>
<tr><td><b>autonomia</b> (autonomy)</td><td>Tests 2 + 1</td><td>From 20 cm with the tube (grey PVC, Ø 11 cm) in
front: avoid it without touching it, reach the riser in ≤ 1 min and climb.</td></tr></table>

<h2>3. File layout</h2>
<p>Everything in a single package, <code>stair_climber_controllers</code> (folder <code>controllers/</code>). <b>No
new packages are created</b>: C++ nodes, emotes, gaits and launch files are created inside your folder.</p>
<pre>controllers/
├── TORNEO.md              full rules (for you and your agent)
├── seleccion.txt          selected controller per category (only the referee changes it)
├── torneo/evaluar.py      THE evaluator, the same for everyone (do not touch)
├── torneo/escenarios.yaml scenarios and batteries
├── referencia/climb_178/  what exists today (climb_178 emote per step) = TEMPLATE
└── erik/ justo/ juan/ rosi/
    └── &lt;controller&gt;/              one folder per version, e.g. juan/empuje_corto
        ├── controller.cmake       controller_node(climb src/climb.cpp)
        ├── launch/&lt;person&gt;_&lt;controller&gt;.launch.py
        ├── src/*.cpp              C++ nodes
        ├── config/                your emotes, gait, parameters
        ├── resultados/            evaluator JSON
        └── README.md              idea, how to launch it, results</pre>
<p>Names: executables <code>&lt;person&gt;_&lt;controller&gt;_&lt;node&gt;</code> (set by <code>controller_node()</code>);
own topics under <code>/stair_climber/&lt;person&gt;_&lt;controller&gt;/...</code>. Only what you ask for is built:</p>
<pre>colcon build --symlink-install --packages-select stair_climber_controllers \\
    --cmake-args -DCONTROLLERS=juan
# or: juan/empuje_corto (one) · all (all of them, CI) · seleccion (what the Pi builds, default)</pre>

<h2>4. Contract: what a controller must meet</h2>
<ul>
<li>The evaluator and the real robot start the simulation or the robot <b>without locomotion</b>. Your launch file
<code>launch/&lt;person&gt;_&lt;controller&gt;.launch.py</code> (argument <code>use_sim_time</code>) starts everything
else.</li>
<li>If you use the crawl and the emotes: include <code>lsrc_movement.launch.py</code> with <code>params_file</code> =
the robot YAML from the repo (not changed) and <code>gait_file</code> / <code>emotes_file</code> = yours. The example
is in <code>referencia/climb_178</code>.</li>
<li><b>Start:</b> service <code>/stair_climber/start</code> (<code>std_srvs/Trigger</code>). It answers right away and
starts; do not move before. The stopwatch starts there. Recommended: <code>/stair_climber/stop</code> and the state on
<code>/stair_climber/controller_state</code>.</li>
<li>You can use what the real robot has: <code>/front_distance</code>, camera, <code>/vision/*</code>,
<code>/joint_states</code>, the leg controller, FTG/KT/emotes.</li>
</ul>
<p><b>Disqualifies:</b></p>
<ul>
<li>using Gazebo ground truth (topics, services or the <code>gz</code> CLI, poses, <code>set_pose</code>);</li>
<li>changing the model, the world, the physics or the <code>servo_effort</code>;</li>
<li>touching the evaluator, <code>seleccion.txt</code>, the reference or someone else's folder;</li>
<li>changing shared code (the other packages, lsrc) from the tournament (that goes in a separate PR, telling
everyone);</li>
<li>adding dependencies without agreeing on them.</li>
</ul>
<p>It has to run on the <b>Pi 3B</b> (≈ 10 times slower than a laptop): nodes in C++. The evaluator measures the
controller's CPU; if it goes over 25 % of one PC core, it has to be justified.</p>

<h2>5. Metrics and scoring (computed by evaluar.py, the same for everyone)</h2>
<p>The evaluator launches each scenario in Gazebo without GUI and measures with Gazebo ground truth (which the
controller cannot use), in simulation time from the call to <code>start</code>.</p>
<table><tr><th style="width:24%">Concept</th><th>Definition</th></tr>
<tr><td>Step climbed</td><td>For 3 s in a row: the head (base_link) at tread height (−15 mm) and past the edge
(+4 cm), both feet above the tread (−10 mm) and |roll| ≤ 30°.</td></tr>
<tr><td>Step time</td><td>The 1st from <code>start</code> (approach included); the rest, from the previous
step.</td></tr>
<tr><td>Step points</td><td>1 if it takes ≤ 60 s; otherwise max(0.25, 1 − (t − 60)/120). So 90 s → 0.75, 120 s →
0.5 and ≥ 150 s → 0.25.</td></tr>
<tr><td>Fall (−1, the attempt ends)</td><td>|roll| &gt; 60°, |pitch| &gt; 75°, dropping off a step already climbed
(8 cm) or leaving by the side.</td></tr>
<tr><td>Stability</td><td>−0.25 if at any time |roll| &gt; 20°; −0.25 if it ends with |yaw| &gt; 25°.</td></tr>
<tr><td>Tube contact (autonomy)</td><td>−1 if the tube (movable, 0.5 kg) moves &gt; 1 cm or tilts &gt; 3°.</td></tr>
<tr><td>Riser (autonomy)</td><td>Robot front ≤ 3 cm from the riser, |yaw| ≤ 20°: 1 point if within ≤ 60 s;
otherwise max(0.25, 1 − (t − 60)/240).</td></tr></table>
<table><tr><th style="width:14%">Category</th><th>Points of an attempt</th><th style="width:20%">Score (0-100)</th>
<th style="width:9%">Limit</th></tr>
<tr><td>subida</td><td>Σ step points (max. 3) − fall − stability</td><td>100 · mean / 3</td><td>450 s</td></tr>
<tr><td>autonomia</td><td>riser + 0.5 · Σ steps − contact − fall − stability (max. 2.5)</td><td>100 · mean /
2.5</td><td>600 s</td></tr></table>
<p><b>Ranking:</b> score. With less than 2 points of difference, reliability decides (% of attempts with ≥ 1 step and
no fall) and then the mean time per step. Max roll and pitch, drift, CPU and RTF are also reported. An attempt with
RTF &lt; 0.5 or in which the KT cut a step for time (simulation slower than real time) is invalid and repeated:
evaluate with the computer idle.</p>

<h2>6. Scenarios: the disturbances aim at sim-to-real (estimated values)</h2>
<table><tr><th>subida</th><th>autonomia</th></tr>
<tr><td>nominal (20 cm, straight) · giro_izq / giro_der (±10°) · lejos (30 cm) · par_bajo (servos at 2.0 N·m) ·
lastre_50g (different mass) · resbala (μ 0.5 on the floor and the staircase: in the lab the feet slip)</td>
<td>tubo_centro · tubo_izq / tubo_der (±8 cm) · girado (+10°) · tubo_resbala (μ 0.5)</td></tr></table>
<table><tr><th style="width:12%">Battery</th><th>What</th><th style="width:30%">What for (with --velocidad 0
--paralelo 4)</th></tr>
<tr><td>rapida</td><td>subida: nominal + giro_der; autonomia: tubo_centro (×1)</td><td>Iterating: ≈ 5 min</td></tr>
<tr><td>oficial</td><td>Every scenario of the category, ×2</td><td>Submitting: ≈ 21-24 min (2 h in real
time)</td></tr></table>
<pre>ros2 run stair_climber_controllers evaluar.py juan/empuje_corto subida \\
    --velocidad 0 --paralelo 4                                     # quick
ros2 run stair_climber_controllers evaluar.py juan/empuje_corto subida --bateria oficial \\
    --velocidad 0 --paralelo 4 \\
    --salida src/stair_climber/controllers/juan/empuje_corto/resultados/
# debugging: --escenario resbala --repeticiones 1 --gui</pre>
<p class="small">The JSON stores every attempt, the score, the commit and the model hash: only results with the same
model are compared. <code>--velocidad 0</code> = Gazebo as fast as possible; <code>--paralelo N</code> = N attempts at
once (at most cores / 4). Every attempt has to run at RTF ≥ 1: slower, the KT cuts the emotes and the attempt is
invalid; then lower <code>--paralelo</code>.</p>

<h2>7. Submission (before 19-Dec, 23:59)</h2>
<ul>
<li>Branch <code>torneo/&lt;person&gt;</code>, PR to main that only touches <code>controllers/&lt;person&gt;/</code>,
with green CI and no AI attribution in the commits.</li>
<li>At most 2 candidates per person and category, marked in their README (<code>Candidato: subida</code>).</li>
<li>Controller README: the idea, how to launch it, the official battery table (with its JSON in
<code>resultados/</code>) and its limitations.</li>
<li>Log your work in <code>docs/contribuciones.md</code> (it counts for the self-assessment).</li>
</ul>

<h2>8. Final on the real robot (20-Dec)</h2>
<p>The best 2 of each category, 3 attempts each on the Lab III staircase from 20 cm (and with the tube in autonomy).
Scored with the same formulas, with video and stopwatch: fall = someone has to hold the robot. The best mean on the
real robot wins; on a tie, the simulation decides.</p>

<h2>9. Rules for your AI agent</h2>
<ul>
<li>It works only in <code>controllers/&lt;your person&gt;/</code>; if it thinks something else needs touching, it
asks you.</li>
<li>It always evaluates with <code>evaluar.py</code> without changing it; if it finds a bug in the evaluator, it
reports it instead of fixing it in its branch.</li>
<li>Simulations without GUI, one at a time, and no processes left alive at the end.</li>
<li>On the Pi, nothing you did not ask for, respecting <code>/root/CLAUDE.md</code> (<code>calleja status</code>
before anything).</li>
<li>No AI attribution in commits or PRs (<code>CONTRIBUTING.md</code>).</li>
</ul>
<p>Questions about the rules go to Justo. If a rule gets in the way, the change is proposed by PR before the
deadline.</p>
'''

STYLE = '''
@page { size: A4; margin: 14mm 15mm 16mm 15mm;
  @bottom-left { content: "Calleja (stair_climber) · Controller tournament · full rules in controllers/TORNEO.md";
                 font-size: 7pt; color: #777; }
  @bottom-right { content: counter(page); font-size: 7pt; color: #777; } }
body { font-family: "DejaVu Sans", Arial, sans-serif; font-size: 8.6pt; line-height: 1.36; color: #222; }
h1 { text-align: center; font-size: 16pt; margin: 0 0 1mm 0; color: #1f3b63; }
.subt { text-align: center; color: #555; margin-bottom: 3mm; }
h2 { font-size: 11pt; color: #1f3b63; margin: 4mm 0 1.5mm 0; }
.box { background: #eef3fa; border: 1px solid #c6d4e8; padding: 2.5mm 3.5mm; }
table { border-collapse: collapse; width: 100%; margin: 1.5mm 0; font-size: 8.2pt; page-break-inside: avoid; }
th { background: #1f3b63; color: white; text-align: left; padding: 1.2mm 1.8mm; }
td { border-bottom: 1px solid #dde3ea; padding: 1.2mm 1.8mm; vertical-align: top; }
tr:nth-child(odd) td { background: #f7f9fc; }
pre { page-break-inside: avoid; background: #f3f3f3; padding: 2mm 3mm; font-size: 7.6pt; margin: 1.5mm 0; line-height: 1.3; }
code { font-family: "DejaVu Sans Mono", monospace; font-size: 7.8pt; }
ul { margin: 1mm 0; padding-left: 5mm; } li { margin-bottom: 0.8mm; }
.small { font-size: 7.8pt; color: #444; }
'''


def main():
    chrome = shutil.which('google-chrome') or shutil.which('chromium') or shutil.which('chromium-browser')
    if not chrome:
        sys.exit('Google Chrome/Chromium not found')
    tmp = tempfile.mkdtemp(prefix='calleja_torneo_')
    page = os.path.join(tmp, 'tournament.html')
    with open(page, 'w', encoding='utf-8') as fh:
        fh.write('<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>Calleja controller tournament'
                 f'</title><style>{STYLE}</style></head><body>{BODY}</body></html>')
    subprocess.run([chrome, '--headless=new', '--disable-gpu', f'--user-data-dir={tmp}/profile',
                    '--no-pdf-header-footer', f'--print-to-pdf={OUT_PDF}', 'file://' + page],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    shutil.rmtree(tmp, ignore_errors=True)
    print('written', OUT_PDF)


if __name__ == '__main__':
    main()
