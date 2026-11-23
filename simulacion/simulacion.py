
import pybullet as p
import pybullet_data
import time
import os

# =====================================================
# 1. INICIAR PYBULLET
# =====================================================

physicsClient = p.connect(p.GUI)

p.setAdditionalSearchPath(pybullet_data.getDataPath())
p.setGravity(0, 0, -9.81)
p.setTimeStep(1.0 / 240.0)

# =====================================================
# 2. CARGAR ENTORNO
# =====================================================

planeId = p.loadURDF("plane.urdf")

stairsId = p.loadURDF(
    "escalera.urdf",
    basePosition=[0, 0.5, 0],
    useFixedBase=True
)

# =====================================================
# 3. CARGAR ROBOT
# =====================================================

robotId = p.loadURDF(
    os.path.join("urdf", "stair_climber.urdf"),
    basePosition=[0, 0, 0.20],
    useFixedBase=False
)

# =====================================================
# 4. IDENTIFICAR ARTICULACIONES
# =====================================================

joints = {}

print("\nARTICULACIONES DEL ROBOT")

for i in range(p.getNumJoints(robotId)):

    info = p.getJointInfo(robotId, i)

    jointName = info[1].decode("utf-8")
    jointType = info[2]

    # Solo articulaciones móviles
    if jointType == p.JOINT_REVOLUTE:

        lowerLimit = info[8]
        upperLimit = info[9]

        # Posición inicial
        initialPosition = p.getJointState(robotId, i)[0]

        print(i, jointName, lowerLimit, upperLimit)

        joints[jointName] = {
            "index": i,
            "lower": lowerLimit,
            "upper": upperLimit,
            "slider": p.addUserDebugParameter(
                jointName,
                lowerLimit,
                upperLimit,
                initialPosition
            )
        }

# =====================================================
# 5. CONFIGURAR CÁMARA
# =====================================================

p.resetDebugVisualizerCamera(
    cameraDistance=2.5,
    cameraYaw=45,
    cameraPitch=-25,
    cameraTargetPosition=[0, 0.3, 0.4]
)

# =====================================================
# 6. BUCLE DE SIMULACIÓN Y CONTROL
# =====================================================

try:

    while p.isConnected():

        for jointName, joint in joints.items():

            # Leer posición del slider
            targetPosition = p.readUserDebugParameter(
                joint["slider"]
            )

            # Controlar articulación
            p.setJointMotorControl2(
                bodyUniqueId=robotId,
                jointIndex=joint["index"],
                controlMode=p.POSITION_CONTROL,
                targetPosition=targetPosition,
                force=2.0,
                maxVelocity=3.0
            )

        # Avanzar simulación
        p.stepSimulation()

        time.sleep(1.0 / 240.0)

except KeyboardInterrupt:
    pass

finally:

    if p.isConnected():
        p.disconnect()
