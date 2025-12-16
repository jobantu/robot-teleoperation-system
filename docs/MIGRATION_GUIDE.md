# Migration Guide - Du Projet Actuel à la Nouvelle Structure

Guide complet pour migrer les fichiers de vos deux repos actuels vers la nouvelle structure unifiée.

---

## Table des Matières

1. [Préparation](#préparation)
2. [Migration des Fichiers Teleop](#migration-des-fichiers-teleop)
3. [Migration des Fichiers ROS2](#migration-des-fichiers-ros2)
4. [Adaptation des Imports](#adaptation-des-imports)
5. [Vérification et Tests](#vérification-et-tests)
6. [Finalisation](#finalisation)

---

## Préparation

### Étape 1: Vérifier les Chemins

```bash
# Vérifier que les anciens repos existent
ls -la /home/genji/hand-teleop/
ls -la /home/genji/ros_jazzy/

# Vérifier que le nouveau projet existe
ls -la /home/genji/robot-teleoperation-system/
```

### Étape 2: Créer des Backups

```bash
# Backup des anciens repos
cp -r /home/genji/hand-teleop /home/genji/hand-teleop.backup
cp -r /home/genji/ros_jazzy /home/genji/ros_jazzy.backup

echo "✓ Backups créés"
```

---

## Migration des Fichiers Teleop

### Source Structure

```
/home/genji/hand-teleop/
├── hand_teleop/
│   ├── __init__.py
│   ├── gripper_pose/
│   ├── hand_pose/
│   ├── kinematics/
│   ├── tracking/
│   └── __pycache__/
├── main.py
├── pyproject.toml
└── README.md
```

### Destination Structure

```
/home/genji/robot-teleoperation-system/src/teleop/
├── __init__.py               ← Créé
├── gripper_pose/
├── hand_pose/
├── kinematics/
├── tracking/
├── core/                     ← À créer
└── package.xml               ← À créer
```

### Commandes de Migration

```bash
# 1. Copier le contenu du package teleop
cp -r /home/genji/hand-teleop/hand_teleop/* \
    /home/genji/robot-teleoperation-system/src/teleop/

echo "✓ Fichiers main copiés"

# 2. Copier main.py (sera adapté)
cp /home/genji/hand-teleop/main.py \
    /home/genji/robot-teleoperation-system/examples/

echo "✓ main.py copié dans examples/"

# 3. Vérifier la copie
find /home/genji/robot-teleoperation-system/src/teleop \
    -type f -name "*.py" | wc -l

echo "✓ Migration teleop complète"
```

---

## Migration des Fichiers ROS2

### Source Structure

```
/home/genji/ros_jazzy/src/
├── robot_description/
│   ├── urdf/
│   ├── meshes/
│   ├── worlds/
│   ├── CMakeLists.txt
│   └── package.xml
├── robot_control/
│   ├── launch/
│   ├── config/
│   ├── scripts/
│   ├── src/
│   ├── CMakeLists.txt
│   └── package.xml
└── robot_moveit_config/
    ├── config/
    ├── launch/
    ├── CMakeLists.txt
    └── package.xml
```

### Destination Structure

```
/home/genji/robot-teleoperation-system/src/simulation/
├── robot_description/
│   ├── urdf/
│   ├── meshes/
│   ├── worlds/
│   ├── config/
│   ├── CMakeLists.txt
│   └── package.xml
├── robot_control/
│   ├── launch/
│   ├── config/
│   ├── scripts/
│   ├── src/
│   ├── CMakeLists.txt
│   └── package.xml
└── robot_moveit_config/
    ├── config/
    ├── launch/
    ├── CMakeLists.txt
    └── package.xml
```

### Commandes de Migration

```bash
# 1. Copier robot_description
cp -r /home/genji/ros_jazzy/src/robot_description/* \
    /home/genji/robot-teleoperation-system/src/simulation/robot_description/

echo "✓ robot_description migré"

# 2. Copier robot_control
cp -r /home/genji/ros_jazzy/src/robot_control/* \
    /home/genji/robot-teleoperation-system/src/simulation/robot_control/

echo "✓ robot_control migré"

# 3. Copier robot_moveit_config
cp -r /home/genji/ros_jazzy/src/robot_moveit_config/* \
    /home/genji/robot-teleoperation-system/src/simulation/robot_moveit_config/

echo "✓ robot_moveit_config migré"

# 4. Copier les fichiers Gazebo world
cp -r /home/genji/ros_jazzy/src/robot_description/worlds/* \
    /home/genji/robot-teleoperation-system/src/simulation/robot_description/worlds/

echo "✓ Mondes Gazebo copiés"
```

---

## Migration des Assets

```bash
# Copier les assets
cp -r /home/genji/hand-teleop/assets/* \
    /home/genji/robot-teleoperation-system/assets/

echo "✓ Assets copiés"

# Vérifier
ls -la /home/genji/robot-teleoperation-system/assets/
```

---

## Adaptation des Imports

### Fichiers Python à Adapter

Tous les fichiers Python dans `src/teleop/` et les scripts Python dans `src/simulation/`

### Changements d'Import

```python
# Dans src/teleop/**/*.py

# ❌ AVANT
from hand_teleop.gripper_pose import GripperPose
from hand_teleop.hand_pose.factory import ModelName
from hand_teleop.kinematics import RobotKinematics
from hand_teleop.tracking import KalmanFilter

# ✅ APRÈS
from src.teleop.gripper_pose import GripperPose
from src.teleop.hand_pose.factory import ModelName
from src.teleop.kinematics import RobotKinematics
from src.teleop.tracking import KalmanFilter
```

### Script de Remplacement

```bash
#!/bin/bash
# Remplacer les imports dans tous les fichiers Python

find /home/genji/robot-teleoperation-system/src/teleop -name "*.py" -exec sed -i \
    's/from hand_teleop\./from src.teleop./g' {} \;

find /home/genji/robot-teleoperation-system/src/teleop -name "*.py" -exec sed -i \
    's/import hand_teleop\./import src.teleop./g' {} \;

echo "✓ Imports adaptés"
```

### Adaptations Spécifiques

**1. Dans `src/teleop/core/hand_tracker.py`** (À créer)

```python
# Agréger les imports de tous les modules
from src.teleop.hand_pose.factory import get_hand_pose_estimator, ModelName
from src.teleop.gripper_pose import GripperPoseComputer
from src.teleop.kinematics import RobotKinematics
from src.teleop.tracking import KalmanFilter

class HandTracker:
    """Classe principale unifiée"""
    def __init__(self, model="wilor", **kwargs):
        self.estimator = get_hand_pose_estimator(model)
        self.gripper_computer = GripperPoseComputer()
        self.kinematics = RobotKinematics()
        self.kalman = KalmanFilter()
```

**2. Dans `src/integration/arm_test.py`** (À créer)

```python
# Importer depuis la nouvelle structure
import sys
sys.path.insert(0, '/home/genji/robot-teleoperation-system')

from src.teleop.core.hand_tracker import HandTracker
import rclpy
from trajectory_msgs.msg import JointTrajectory
```

---

## Vérification et Tests

### Étape 1: Vérifier les Fichiers Copiés

```bash
# Compter les fichiers Python
find /home/genji/robot-teleoperation-system/src/teleop -name "*.py" | wc -l
# Devrait être > 50 fichiers

# Vérifier les fichiers URDF
find /home/genji/robot-teleoperation-system/src/simulation -name "*.urdf*" | wc -l
# Devrait être > 0

# Vérifier les package.xml
find /home/genji/robot-teleoperation-system/src/simulation -name "package.xml"
# Devrait trouver 3 fichiers
```

### Étape 2: Tests Python

```bash
cd /home/genji/robot-teleoperation-system

# Test 1: Vérifier les imports
python3 -c "from src.teleop.hand_pose.factory import ModelName; print('✓ Imports OK')"

# Test 2: Vérifier la structure
python3 -c "
import os
for root, dirs, files in os.walk('src/teleop'):
    level = root.replace('src/teleop', '').count(os.sep)
    indent = ' ' * 2 * level
    print(f'{indent}{os.path.basename(root)}/')
    subindent = ' ' * 2 * (level + 1)
    for f in files[:3]:  # Afficher max 3 fichiers par dossier
        print(f'{subindent}{f}')
"
```

### Étape 3: Tests ROS2

```bash
# Source ROS2
source /opt/ros/jazzy/setup.bash

# Test 1: Vérifier les packages
ros2 pkg list | grep robot_

# Test 2: Vérifier les dépendances
cd /home/genji/robot-teleoperation-system
rosdep check --all-keys-only

# Test 3: Build
colcon build --symlink-install
```

### Étape 4: Test de Lancement

```bash
# Source l'environnement
source /home/genji/robot-teleoperation-system/install/setup.bash

# Test simulation
ros2 launch robot_control visual_sim.launch.py &

# Arrêter après quelques secondes
sleep 5
pkill -f "ros2 launch"

echo "✓ Lancement OK"
```

---

## Gestion des Dépendances

### Créer package.xml pour teleop (optionnel)

Si vous voulez que teleop soit un package ROS2:

```bash
cat > /home/genji/robot-teleoperation-system/src/teleop/package.xml << 'EOF'
<?xml version="1.0"?>
<package format="3">
  <name>teleop</name>
  <version>1.0.0</version>
  <description>Hand tracking teleoperation module</description>
  <maintainer email="team@example.com">Your Team</maintainer>
  <license>Apache-2.0</license>
  
  <buildtool_depend>ament_python</buildtool_depend>
  
  <depend>rclpy</depend>
  <depend>trajectory_msgs</depend>
</package>
EOF
```

### Mettre à jour pyproject.toml

Vérifier que `pyproject.toml` inclut toutes les dépendances:

```bash
# Vérifier les extras
grep -A 20 "\[tool.poetry.extras\]" pyproject.toml
```

---

## Finalisation

### Étape 1: Nettoyer les Fichiers

```bash
# Supprimer __pycache__ et fichiers compilés
find /home/genji/robot-teleoperation-system -type d -name "__pycache__" -exec rm -rf {} + 2>/dev/null
find /home/genji/robot-teleoperation-system -type f -name "*.pyc" -delete

# Supprimer fichiers de build ROS
rm -rf /home/genji/robot-teleoperation-system/build/
rm -rf /home/genji/robot-teleoperation-system/install/

echo "✓ Nettoyage complété"
```

### Étape 2: Vérifier Git

```bash
cd /home/genji/robot-teleoperation-system

# Initialiser git
git init

# Vérifier .gitignore
cat .gitignore

# Ajouter tous les fichiers
git add .

# Vérifier ce qui sera committé
git status
```

### Étape 3: Commit Initial

```bash
cd /home/genji/robot-teleoperation-system

git config user.email "your.email@example.com"
git config user.name "Your Name"

git commit -m "Initial commit: unified robot teleoperation system

- Merged hand-teleop and ros_jazzy into single repository
- Unified structure following dev best practices
- Added comprehensive documentation
- Created automated setup and launch scripts
- Prepared for GitHub publication"
```

### Étape 4: Publication GitHub

```bash
# Créer le repo sur GitHub via l'interface web
# Puis:

git remote add origin https://github.com/YOUR_USERNAME/robot-teleoperation-system.git
git branch -M main
git push -u origin main

echo "✓ Repository publié!"
```

---

## Vérification Finale

Exécuter cette checklist:

- [ ] Tous les fichiers Python copiés
- [ ] Tous les fichiers ROS2 copiés
- [ ] Assets copiés
- [ ] Imports adaptés (hand_teleop → src.teleop)
- [ ] Tests Python passent
- [ ] ROS2 build réussit
- [ ] Simulation lance sans erreurs
- [ ] Git repo initialisé
- [ ] Publié sur GitHub

---

## Troubleshooting

### Issue: "ModuleNotFoundError"

```bash
# Solution 1: Vérifier les imports
grep -r "from hand_teleop" /home/genji/robot-teleoperation-system/src/

# Solution 2: Relancer le script de remplacement
find /home/genji/robot-teleoperation-system -name "*.py" -exec sed -i \
    's/from hand_teleop\./from src.teleop./g' {} \;
```

### Issue: "ROS2 package not found"

```bash
# Solution 1: Rebuilder
cd /home/genji/robot-teleoperation-system
colcon build --symlink-install

# Solution 2: Source l'environment
source install/setup.bash
```

### Issue: "File not found in migration"

```bash
# Vérifier les fichiers
ls -R /home/genji/hand-teleop/ | head -50
ls -R /home/genji/ros_jazzy/src/ | head -50

# Recop ier manuellement
```

---

## Migration Complète en Une Seule Ligne

```bash
#!/bin/bash
set -e

# Setup
TELEOP_SRC="/home/genji/hand-teleop"
ROS_SRC="/home/genji/ros_jazzy/src"
DEST="/home/genji/robot-teleoperation-system"

# Backup
cp -r "$TELEOP_SRC" "${TELEOP_SRC}.backup"
cp -r "$ROS_SRC" "${ROS_SRC}.backup"

# Migrate teleop
cp -r "$TELEOP_SRC"/hand_teleop/* "$DEST/src/teleop/"
cp "$TELEOP_SRC"/main.py "$DEST/examples/"
cp -r "$TELEOP_SRC"/assets/* "$DEST/assets/"

# Migrate ROS2
cp -r "$ROS_SRC"/robot_description/* "$DEST/src/simulation/robot_description/"
cp -r "$ROS_SRC"/robot_control/* "$DEST/src/simulation/robot_control/"
cp -r "$ROS_SRC"/robot_moveit_config/* "$DEST/src/simulation/robot_moveit_config/"

# Fix imports
find "$DEST/src/teleop" -name "*.py" -exec sed -i 's/from hand_teleop\./from src.teleop./g' {} \;

# Cleanup
find "$DEST" -type d -name "__pycache__" -exec rm -rf {} + 2>/dev/null
find "$DEST" -type f -name "*.pyc" -delete

# Git
cd "$DEST"
git init
git add .
git commit -m "Initial commit: unified robot teleoperation system"

echo "✓ Migration complète!"
```

---

## Résumé

Après cette migration:

✅ Tous les fichiers sont dans `robot-teleoperation-system`
✅ Les imports sont adaptés
✅ Le projet est prêt pour installation/test
✅ Le repo est prêt pour GitHub

Prochaine étape: `./scripts/setup.sh` 🚀
