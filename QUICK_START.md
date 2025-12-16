# Quick Start Guide

Démarrage rapide pour les utilisateurs pressés! 🚀

---

## ⚡ 5 Minutes Installation

```bash
# 1. Cloner/aller dans le project
cd /home/genji/robot-teleoperation-system

# 2. Lancer setup (sera long ~30-60 min la première fois)
chmod +x scripts/*.sh
./scripts/setup.sh

# ☕ Prendre un café, ça va installer Python, ROS2, etc.

# 3. Source l'environnement
source install/setup.bash

# 4. Lancer le système
./scripts/launch_all.sh --all

# 5. Utiliser!
# Terminal 3: Voir le robot se bouger dans Gazebo
# Terminal 1: Terminal avec caméra montrant votre main
```

Done! 🎉

---

## 📚 Documentation Complète

Pour plus de détails:

| Doc | Temps | Sujet |
|-----|-------|-------|
| [README.md](README.md) | 10 min | Vue d'ensemble |
| [LAUNCH_GUIDE.md](LAUNCH_GUIDE.md) | 20 min | Comment lancer |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | 30 min | Comment ça marche |
| [docs/MIGRATION_GUIDE.md](docs/MIGRATION_GUIDE.md) | 15 min | Migration des fichiers |
| [PROJECT_STRUCTURE.md](PROJECT_STRUCTURE.md) | 15 min | Arborescence |

---

## 🎯 Choses à Savoir

### Le Projet En Bref
- **Teleop + Simulation** en un seul repo
- **Hand tracking** avec webcam
- **Gazebo simulation** avec MoveIt2
- **ROS2 Jazzy** pour la communication

### Dépôt Actuel
- 📁 **Main repo**: `/home/genji/robot-teleoperation-system/`
- 📁 **Old repos**: `/home/genji/hand-teleop/` et `/home/genji/ros_jazzy/`

### État Actuel
- ✅ Structure créée
- ✅ Scripts configurés
- ✅ Docs écrites
- ⏳ Fichiers teleop/simulation à copier (voir MIGRATION_GUIDE.md)

---

## 🚀 À Faire Ensuite

1. **Copier les fichiers** (1-2 heures)
   ```bash
   # Voir docs/MIGRATION_GUIDE.md pour les commandes exactes
   cp -r /home/genji/hand-teleop/hand_teleop/* \
       /home/genji/robot-teleoperation-system/src/teleop/
   # etc...
   ```

2. **Tester** (30 minutes)
   ```bash
   ./scripts/setup.sh
   ./scripts/build.sh
   ```

3. **Publier sur GitHub** (15 minutes)
   ```bash
   git init
   git add .
   git commit -m "Initial commit"
   git push
   ```

---

## 🆘 Problèmes Courants

**Q: "Setup.sh ne trouve pas ROS2"**
> A: Normal, il va l'installer. Être patient (~30 min)

**Q: "Module not found: src.teleop"**
> A: Vous n'avez pas fait `source install/setup.bash`

**Q: "Gazebo ne s'ouvre pas"**
> A: Voir [LAUNCH_GUIDE.md](LAUNCH_GUIDE.md) section Troubleshooting

**Q: "Où sont les fichiers teleop?"**
> A: À copier depuis `/home/genji/hand-teleop/` (voir MIGRATION_GUIDE.md)

---

## 📞 Besoin d'Aide?

- 📖 Lire [README.md](README.md)
- 🚀 Lire [LAUNCH_GUIDE.md](LAUNCH_GUIDE.md)
- 🔧 Lire [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md) (À créer)
- 💬 Ouvrir une issue GitHub

---

## 🏃 Commandes Essentielles

```bash
# Installation (première fois seulement)
./scripts/setup.sh

# Build (après modifications)
./scripts/build.sh

# Lancer
./scripts/launch_all.sh --all

# Nettoyer
./scripts/clean.sh

# Voir la structure
tree -L 2

# Mettre à jour le code depuis old repos
# Voir docs/MIGRATION_GUIDE.md
```

---

Prêt? Commencez par [README.md](README.md) ou [LAUNCH_GUIDE.md](LAUNCH_GUIDE.md)! 🚀
