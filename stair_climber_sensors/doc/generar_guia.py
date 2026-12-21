#!/usr/bin/env python3
"""Generate HC-SR04_quick_guide.pdf, the English edition of the HC-SR04 quick guide.

The original (spanish/HC-SR04_guia_rapida.pdf, 13-Dec-2026) was made by hand in HTML and has no source in the
repo. This script redraws the same content (usage, published message, node and driver) as HTML + inline SVG and
Google Chrome (headless) prints it to PDF. Keep it in line with src/gpio.cpp, src/hc_sr04_node.cpp and
config/hc_sr04.yaml.

Usage: python3 stair_climber_sensors/doc/generar_guia.py
Output: stair_climber_sensors/doc/HC-SR04_quick_guide.pdf
"""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_PDF = os.path.join(HERE, 'HC-SR04_quick_guide.pdf')


def node(x, y, w, h, fill, stroke, title, *lines, dash=False):
    d = ' stroke-dasharray="4,3"' if dash else ''
    t = [f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="5" fill="{fill}" stroke="{stroke}" '
         f'stroke-width="1.3"{d}/>',
         f'<text x="{x + w / 2}" y="{y + 15}" class="nt">{title}</text>']
    for k, ln in enumerate(lines):
        t.append(f'<text x="{x + w / 2}" y="{y + 28 + 10 * k}" class="ns">{ln}</text>')
    return ''.join(t)


def arrow(x0, y0, x1, y1, dash=False):
    d = ' stroke-dasharray="4,3"' if dash else ''
    return (f'<line x1="{x0}" y1="{y0}" x2="{x1}" y2="{y1}" stroke="#555" stroke-width="1.2" '
            f'marker-end="url(#ah)"{d}/>')


def arch_svg():
    s = ['<defs><marker id="ah" markerWidth="8" markerHeight="8" refX="7" refY="4" orient="auto">'
         '<path d="M0,0 L8,4 L0,8 z" fill="#555"/></marker></defs>']
    s.append('<rect x="128" y="62" width="180" height="100" rx="6" fill="none" stroke="#999" '
             'stroke-dasharray="4,3"/>')
    s.append('<text x="218" y="75" class="ns">hc_sr04 process (Raspberry Pi)</text>')
    s.append(node(10, 92, 72, 44, '#e8f0fb', '#2f6fd6', 'HC-SR04', 'sensor (5 V)'))
    s.append(node(140, 82, 70, 70, '#fdeedd', '#e08a1e', 'driver', 'HcSr04Gpio', 'src/gpio.cpp', '(libgpiod v1)'))
    s.append(node(226, 82, 72, 70, '#e5f5ea', '#1a9a5a', 'hc_sr04', 'time → metres', 'median of 5', '15 Hz'))
    s.append(f'<ellipse cx="368" cy="117" rx="46" ry="20" fill="#fff6c8" stroke="#c9a400" stroke-width="1.3"/>')
    s.append('<text x="368" y="115" class="nt">/front_distance</text>')
    s.append('<text x="368" y="127" class="ns">sensor_msgs/Range</text>')
    s.append(node(440, 20, 85, 40, '#e5f5ea', '#1a9a5a', 'front_distance', '_monitor', 'log + LEDs + timeout'))
    s.append(node(440, 150, 85, 36, '#f4f4f4', '#777', 'orchestrator', 'task 8 (future)', dash=True))
    s.append(node(318, 170, 90, 36, '#f4f4f4', '#777', 'simulated sensor', 'Gazebo, task 7', dash=True))
    s.append(arrow(82, 106, 140, 106))
    s.append('<text x="110" y="100" class="ns">ECHO</text>')
    s.append(arrow(140, 128, 82, 128))
    s.append('<text x="110" y="141" class="ns">TRIG</text>')
    s.append(arrow(210, 117, 226, 117))
    s.append(arrow(298, 117, 322, 117))
    s.append(arrow(400, 103, 440, 55))
    s.append(arrow(405, 130, 440, 160, dash=True))
    s.append(arrow(363, 170, 366, 139, dash=True))
    return f'<svg viewBox="0 0 535 210" class="dia">{"".join(s)}</svg>'


def timing_svg():
    s = []
    s.append('<text x="10" y="32" class="lb">TRIG</text>')
    s.append('<polyline points="50,40 80,40 80,20 100,20 100,40 520,40" fill="none" stroke="#222" '
             'stroke-width="1.6"/>')
    s.append('<text x="90" y="15" class="ns">10 µs</text>')
    s.append('<text x="10" y="92" class="lb">ECHO</text>')
    s.append('<polyline points="50,100 170,100 170,72 400,72 400,100 520,100" fill="none" stroke="#1a5fd0" '
             'stroke-width="1.6"/>')
    for k in range(8):
        x = 108 + k * 6
        s.append(f'<polyline points="{x},112 {x + 3},104 {x + 6},112" fill="none" stroke="#e08a1e" '
                 f'stroke-width="1"/>')
    s.append('<text x="128" y="124" class="ns">8 pulses at 40 kHz</text>')
    s.append('<text x="170" y="66" class="ns" fill="#c0392b">rising edge</text>')
    s.append('<text x="400" y="66" class="ns" fill="#c0392b">falling edge</text>')
    s.append('<text x="285" y="86" class="ns">the kernel records the exact time of each edge</text>')
    s.append('<line x1="170" y1="132" x2="400" y2="132" stroke="#333" marker-start="url(#ah2)" '
             'marker-end="url(#ah2)"/>')
    s.append('<text x="285" y="146" class="ns">t = round trip of the sound → distance = t · 343 m/s / 2</text>')
    defs = ('<defs><marker id="ah2" markerWidth="8" markerHeight="8" refX="4" refY="4" orient="auto-start-reverse">'
            '<path d="M0,0 L8,4 L0,8 z" fill="#333"/></marker></defs>')
    return f'<svg viewBox="0 0 530 155" class="dia">{defs}{"".join(s)}</svg>'


def html():
    return f'''<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>HC-SR04 on Calleja</title>
<style>
@page {{ size: A4; margin: 16mm 17mm; }}
body {{ font-family: "DejaVu Sans", Arial, sans-serif; font-size: 9.3pt; line-height: 1.42; color: #222; }}
h1 {{ text-align: center; color: #1f3b63; font-size: 18pt; margin: 4mm 0 2mm 0; }}
.subt {{ text-align: center; color: #444; font-size: 10pt; }}
.date {{ text-align: center; color: #777; font-size: 8pt; margin: 3mm 0 6mm 0; }}
h2 {{ color: #1f3b63; font-size: 13pt; border-bottom: 1px solid #1f3b63; padding-bottom: 1mm; margin-top: 6mm; }}
h3 {{ color: #1f3b63; font-size: 10.5pt; margin: 4mm 0 1.5mm 0; }}
code, .mono {{ font-family: "DejaVu Sans Mono", monospace; font-size: 8.2pt; background: #f1f1f1; padding: 0 1mm; }}
.callout {{ border: 1.5px solid #e0a020; background: #fff8e6; border-radius: 2mm; padding: 2.5mm 4mm; margin: 3mm 0; }}
.callout .k {{ font-size: 7.5pt; font-weight: bold; color: #8a5a00; letter-spacing: 0.5px; }}
.callout .big {{ font-size: 11pt; margin: 1mm 0; }}
.callout .s {{ font-size: 8pt; color: #666; }}
table {{ border-collapse: collapse; width: 100%; font-size: 8.4pt; margin: 2mm 0; }}
th {{ background: #e9eef5; text-align: left; padding: 1.4mm 2mm; border: 1px solid #ccd5e0; }}
td {{ padding: 1.4mm 2mm; border: 1px solid #dde3ea; vertical-align: top; }}
pre {{ background: #f3f3f3; border-left: 3px solid #1f3b63; padding: 2mm 3mm; font-size: 8pt; margin: 2mm 0;
      white-space: pre-wrap; }}
.cm {{ color: #b45f06; }}
.dia {{ width: 100%; }}
.dia text {{ font-family: "DejaVu Sans", Arial, sans-serif; text-anchor: middle; }}
.nt {{ font-size: 8.5px; font-weight: bold; fill: #222; }}
.ns {{ font-size: 6.8px; fill: #555; }}
.lb {{ font-size: 9px; font-weight: bold; fill: #222; text-anchor: start !important; }}
.legend {{ font-size: 7.5pt; color: #666; }}
.pb {{ page-break-before: always; }}
ol li, ul li {{ margin-bottom: 1mm; }}
</style></head><body>

<h1>HC-SR04 on Calleja: quick guide</h1>
<div class="subt">How to use it, what it publishes, how the node works and how the driver works</div>
<div class="date">13 December 2026 · stair_climber_sensors · English edition of <code>spanish/HC-SR04_guia_rapida.pdf</code></div>

<h2>1 What it is</h2>
<p>The <code>stair_climber_sensors</code> package reads the <b>HC-SR04 ultrasonic sensor</b> from the GPIO of the
Raspberry Pi 3B and publishes the <b>front distance</b> in ROS 2. The orchestrator (task 8) will use it to know
when it is close to the riser or to an obstacle.</p>
<div class="callout"><div class="k">WHAT IT PUBLISHES</div>
<div class="big">Topic <code>/front_distance</code> · type <code>sensor_msgs/msg/Range</code> · ≈ 15 Hz</div>
<div class="s">The <code>range</code> field carries the distance in metres. Details in section 3.</div></div>
{arch_svg()}
<div class="legend">Dashed line: what other tasks will do with the same topic, without changing anything in this
one.</div>
<table><tr><th>Part</th><th>What it does</th></tr>
<tr><td><b>Driver</b> (<code>src/gpio.cpp</code>)</td><td>Talks to the pins: fires TRIG and measures how long the
ECHO pulse lasts</td></tr>
<tr><td><b>Node hc_sr04</b></td><td>Uses the driver 15 times per second, converts the time to metres, filters and
publishes</td></tr>
<tr><td><b>Node front_distance_monitor</b></td><td>Reads what is published and shows it (log and LEDs). Optional,
for testing</td></tr>
<tr><td><b>hc_sr04_probe</b></td><td>Sensor test without ROS, with the same driver</td></tr></table>

<div class="pb"></div>
<h2>2 How to use it (on the Pi, as root)</h2>
<h3>2.1 Minimum wiring</h3>
<table><tr><th>HC-SR04</th><th>Raspberry Pi</th></tr>
<tr><td>VCC</td><td>pin 2 (<b>5 V</b>)</td></tr><tr><td>GND</td><td>pin 14 (GND)</td></tr>
<tr><td>Trig</td><td>pin 16 (GPIO23), direct</td></tr>
<tr><td>Echo</td><td>pin 18 (GPIO24) <b>through the divider</b>: Echo → 1 kΩ → pin 18, and from pin 18 → 2 kΩ →
GND</td></tr></table>
<p><b>Important.</b> The sensor needs <b>5 V</b> on VCC: powered at 3.3 V it does not respond (the probe gives
<code>NO ECHO</code>, checked on 12-Dec). And at 5 V the Echo also outputs 5 V, which <b>burns the GPIO</b> if
connected directly: that is why the divider is mandatory (<code>5 V · 2k / 3k = 3.3 V</code>). If there is no 2 kΩ
resistor, <b>three of 1 kΩ</b> work (one on top, two in series below). Power off the Pi before wiring.</p>
<h3>2.2 Every time you power on the Pi</h3>
<pre>loadkeys es                     <span class="cm"># Spanish keyboard</span>
cd ~/calleja_ws
source install/setup.bash</pre>
<h3>2.3 Build (only if you change the code)</h3>
<pre>cd ~/calleja_ws
MAKEFLAGS=-j1 colcon build       <span class="cm"># a few minutes on the Pi 3B</span>
source install/setup.bash</pre>
<h3>2.4 Test and launch</h3>
<pre>ros2 run stair_climber_sensors hc_sr04_probe          <span class="cm"># 1) no ROS: one line per reading, Ctrl+C to exit</span>
ros2 launch stair_climber_sensors hc_sr04.launch.py monitor:=true    <span class="cm"># 2) node + reader that prints the cm</span>
ros2 launch stair_climber_sensors hc_sr04.launch.py   <span class="cm"># 3) node only (as it will run on the robot)</span></pre>
<p>To watch the topic while the node runs, open <b>another console</b> with <b>Alt+F2</b>, log in as root, run the
three commands of “Every time you power on” and:</p>
<pre>ros2 topic echo /front_distance --field range   <span class="cm"># the distance in metres</span>
ros2 topic hz /front_distance                   <span class="cm"># about 15 per second</span></pre>
<p>Go back to the first console with <b>Alt+F1</b>.</p>
<table><tr><th>If you see</th><th>What to check</th></tr>
<tr><td><code>NO ECHO</code> / <code>No echo from the HC-SR04</code></td><td>VCC at 5 V (pin 2), GND, Trig on pin 16,
the divider and pin 18</td></tr>
<tr><td><code>out of range</code> all the time</td><td>There is nothing ahead closer than 4 m</td></tr>
<tr><td><code>Device or resource busy</code></td><td>Another program is using the pin (was a node left open in
another console?)</td></tr></table>

<div class="pb"></div>
<h2>3 What it publishes</h2>
<div class="callout"><div class="k">PUBLISHED MESSAGE</div>
<div class="big">Type: <code>sensor_msgs/msg/Range</code></div>
<div class="big">Topic: <code>/front_distance</code></div>
<div class="s">Rate ≈ 15 Hz · default QoS (reliable, depth 10) · node <code>hc_sr04</code></div></div>
<p><code>sensor_msgs/msg/Range</code> is the <b>standard</b> ROS 2 message for a single-ray distance sensor (like a
one-ray LaserScan), so there is <b>no custom message</b> to create or build: it comes with ROS 2. Its definition can
be seen on the Pi with <code>ros2 interface show sensor_msgs/msg/Range</code>.</p>
<table><tr><th>Field</th><th>Type</th><th>Value set by the node</th></tr>
<tr><td><code>header.stamp</code></td><td>time (<code>sec</code>, <code>nanosec</code>)</td><td>Time of the
measurement</td></tr>
<tr><td><code>header.frame_id</code></td><td>text</td><td><code>ultrasonic_link</code> (where the sensor is on the
robot; task 7 creates the link)</td></tr>
<tr><td><code>radiation_type</code></td><td><code>uint8</code></td><td>0 = ULTRASOUND</td></tr>
<tr><td><code>field_of_view</code></td><td><code>float32</code>, rad</td><td>0.2618 (15°, datasheet)</td></tr>
<tr><td><code>min_range</code></td><td><code>float32</code>, m</td><td>0.02 (datasheet)</td></tr>
<tr><td><code>max_range</code></td><td><code>float32</code>, m</td><td>4.0 (datasheet)</td></tr>
<tr><td><b><code>range</code></b></td><td><code>float32</code>, m</td><td><b>The measured distance, already
filtered</b> (0.234 = 23.4 cm)</td></tr>
<tr><td><code>variance</code></td><td><code>float32</code></td><td>0 = unknown variance (we do not compute
it)</td></tr></table>
<p>Special values of <code>range</code>, according to the message definition:</p>
<ul><li><b><code>-inf</code></b>: something closer than <code>min_range</code> (2 cm).</li>
<li><b><code>+inf</code></b>: nothing ahead within <code>max_range</code> (4 m).</li>
<li><b>If the sensor fails</b> (no power, loose wire): <b>no message is published</b>. Whoever uses it should treat
it as a “failure” if more than 0.5 s pass without messages, instead of receiving a made-up distance.</li></ul>
<p>Example of the output of <code>ros2 topic echo /front_distance --once</code> (object at about 23 cm; the stamp
numbers change with every message):</p>
<pre>header:
  stamp:
    sec: 1765588012
    nanosec: 418273645
  frame_id: ultrasonic_link
radiation_type: 0
field_of_view: 0.2617999911308289
min_range: 0.019999999552965164
max_range: 4.0
range: 0.23410001397132874
variance: 0.0
---</pre>
<p>The odd decimals (<code>0.2617999…</code>) are normal: <code>float32</code> does not store 0.2618 exactly. To
see only the distance: <code>ros2 topic echo /front_distance --field range</code>.</p>

<h2>4 How the hc_sr04 node works</h2>
<p>Every 1/15 s (a ROS timer):</p>
<ol><li>It calls the driver, which fires the sensor and returns how long the ECHO pulse lasted.</li>
<li>It converts the time to distance: <code>d = t · 343 m/s / 2</code> (round trip of the sound, air at ≈ 20
°C).</li>
<li>If <code>d &lt; 0.02 m</code> it sets <code>-inf</code>; if there was no echo within range, <code>+inf</code>.</li>
<li><b>Median filter</b> of the last 5 readings: a single bad reading (an odd echo) does not change the
result.</li>
<li>It publishes the <code>Range</code>. If the driver says the sensor did not answer, it does not publish and warns
in the log every 2 s.</li></ol>
<p>It does not fire faster because the datasheet asks for at least 60 ms between measurements so that the echoes do
not mix (16.7 Hz at most). Pins, rate and filter are changed in <code>config/hc_sr04.yaml</code> without touching the
code.</p>

<h2>5 How the driver works (<code>src/gpio.cpp</code>)</h2>
{timing_svg()}
<p>The driver uses <b>libgpiod v1</b> (the Ubuntu 24.04 version), which talks to the GPIO through the kernel
(<code>/dev/gpiochip0</code>). At start-up it requests two lines: <b>GPIO23 as output</b> (TRIG) and <b>GPIO24 as
input with edge events</b> (ECHO): the kernel records the exact time each time ECHO goes up or down.</p>
<p>Each measurement (<code>HcSr04Gpio::measure</code>):</p>
<ol><li><b>Clears</b> any edges left pending from the previous measurement (an echo that arrived late).</li>
<li><b>Fires</b>: TRIG to 1 for 10 µs and back to 0.</li>
<li><b>Waits for the rising edge</b> of ECHO (the sensor starts listening).</li>
<li><b>Waits for the falling edge</b> (the echo comes back).</li>
<li><b>Duration = falling time − rising time</b>, with the kernel timestamps.</li></ol>
<p>The wait has a <b>time limit</b>: the time the echo from 4 m would take (23 ms) + 2 ms. The result can be:</p>
<table><tr><th>Result</th><th>When</th><th>What the node does</th></tr>
<tr><td><code>kOk</code></td><td>Rise and fall in time</td><td>Computes the distance</td></tr>
<tr><td><code>kNoEchoEnd</code></td><td>It rose but did not fall in time</td><td>+inf (nothing within 4 m)</td></tr>
<tr><td><code>kNoEchoStart</code></td><td>It did not even rise</td><td>Sensor failure: does not publish</td></tr></table>
<p><b>Why kernel timestamps and not a loop watching the pin:</b> a normal program on Linux can be paused for a few
milliseconds when the system is busy, and 1 ms is 17 cm of error. The time the kernel records when the edge
arrives does not depend on that.</p>
<p>The same file has <code>GpioOutput</code>, a simple output the reader uses to turn on the LEDs.</p>
</body></html>'''


def main():
    chrome = shutil.which('google-chrome') or shutil.which('chromium') or shutil.which('chromium-browser')
    if not chrome:
        sys.exit('Google Chrome/Chromium not found')
    tmp = tempfile.mkdtemp(prefix='calleja_hcsr04_')
    page = os.path.join(tmp, 'guide.html')
    with open(page, 'w', encoding='utf-8') as fh:
        fh.write(html())
    subprocess.run([chrome, '--headless=new', '--disable-gpu', f'--user-data-dir={tmp}/profile',
                    '--no-pdf-header-footer', '--print-to-pdf-no-header', f'--print-to-pdf={OUT_PDF}',
                    'file://' + page], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    shutil.rmtree(tmp, ignore_errors=True)
    print('written', OUT_PDF)


if __name__ == '__main__':
    main()
