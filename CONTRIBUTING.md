# Contributing to Robot Teleoperation System

Thank you for your interest in contributing! This document provides guidelines and instructions for contributing.

---

## Code of Conduct

Be respectful and constructive. We welcome all contributors regardless of experience level.

---

## How to Contribute

### Reporting Bugs

1. **Check existing issues** - Avoid duplicates
2. **Use the issue template** - Provide clear details
3. **Include environment info**:
   ```bash
   python --version
   ros2 --version
   nvidia-smi  # If using GPU
   ```
4. **Provide minimal reproducible example**

### Suggesting Features

1. **Open a discussion** - Before implementing
2. **Describe the use case** - Why is this needed?
3. **Propose implementation** - If you have ideas

### Contributing Code

#### Setup Development Environment

```bash
# Fork and clone
git clone https://github.com/YOUR_USERNAME/robot-teleoperation-system.git
cd robot-teleoperation-system

# Create feature branch
git checkout -b feature/my-feature

# Install dev dependencies
pip install -e ".[all]"
pip install -e ".[dev]"
```

#### Code Style

```bash
# Format code
black src/ tests/

# Check style
ruff check src/ tests/

# Type checking
mypy src/

# All at once
make lint
```

**Style Guidelines**:
- Line length: 120 characters
- Use type hints
- Docstrings: Google style
- Variable names: snake_case

#### Writing Tests

```python
# tests/unit/test_my_feature.py
import pytest
from src.module.my_feature import MyClass

class TestMyClass:
    def setup_method(self):
        """Setup before each test"""
        self.obj = MyClass()
    
    def test_basic_functionality(self):
        """Test basic behavior"""
        result = self.obj.method()
        assert result is not None
    
    def test_edge_cases(self):
        """Test edge cases"""
        with pytest.raises(ValueError):
            self.obj.method(invalid_input)
```

**Run tests**:
```bash
pytest tests/ -v                      # All tests
pytest tests/unit/test_file.py -v    # Specific file
pytest tests/ --cov=src              # With coverage
```

#### Documentation

**Module docstrings**:
```python
"""
Brief description of module.

Detailed description explaining purpose,
main classes, and usage patterns.

Example:
    Basic usage of this module::
    
        from src.module import MyClass
        obj = MyClass()
        result = obj.method()

Attributes:
    CONSTANT (int): Description

Todo:
    * Improvement 1
    * Improvement 2
"""
```

**Function docstrings**:
```python
def function(param1: str, param2: int) -> bool:
    """
    Brief description.
    
    Longer description if needed.
    
    Args:
        param1: Description of param1
        param2: Description of param2
    
    Returns:
        Description of return value
    
    Raises:
        ValueError: When param1 is empty
        TypeError: When param2 is not int
    
    Example:
        >>> function("test", 42)
        True
    """
```

#### Git Workflow

```bash
# Update from upstream
git fetch origin
git rebase origin/main

# Make commits with clear messages
git commit -m "Add feature: description"
git commit -m "Fix bug: description"
git commit -m "Docs: add tutorial"
git commit -m "Refactor: improve performance"

# Push to your fork
git push origin feature/my-feature

# Open Pull Request on GitHub
```

**Commit Message Format**:
```
<type>: <subject>

<body>

<footer>
```

Types: `feat`, `fix`, `docs`, `refactor`, `test`, `chore`

Example:
```
feat: add hand tracking with MediaPipe backend

Implements MediaPipe hand pose estimation as
an alternative to Wilor for CPU-only systems.

- Add MediaPipeEstimator class
- Update HandTracker factory
- Add tests for MediaPipe

Closes #123
```

### Pull Request Process

1. **Before submitting**:
   ```bash
   pytest tests/
   black src/ tests/
   mypy src/
   ```

2. **PR description**:
   - What does this PR do?
   - Why is this change needed?
   - How can reviewers test?
   - Closes: #issue_number

3. **Respond to reviews** professionally

4. **Keep PR focused** - One feature per PR

---

## Project Structure

When adding new features:

```
src/
├── teleop/
│   ├── hand_pose/        # Hand detection models
│   ├── gripper_pose/     # Gripper control
│   ├── kinematics/       # Robot kinematics
│   ├── tracking/         # Filtering & smoothing
│   └── core/             # Main classes
├── simulation/           # ROS2 packages
└── integration/          # Bridge components

tests/
├── unit/                 # Unit tests
└── integration/          # Integration tests

docs/
├── ARCHITECTURE.md       # System design
└── API.md               # API reference
```

---

## Development Commands

```bash
# Run all tests
pytest tests/ -v

# Run with coverage
pytest tests/ --cov=src --cov-report=html

# Format code
black src/ tests/

# Lint check
ruff check src/

# Type check
mypy src/

# Build documentation
cd docs/
make html
```

---

## Areas for Contribution

### High Priority
- [ ] Complete MQTT forwarder implementation
- [ ] Additional hand tracking models
- [ ] Improve ROS2 bridge reliability
- [ ] GPU memory optimization

### Medium Priority
- [ ] Add more unit tests
- [ ] Documentation improvements
- [ ] Performance benchmarking
- [ ] Docker optimization

### Low Priority
- [ ] UI improvements
- [ ] Example notebooks
- [ ] Blog posts
- [ ] Conference papers

---

## Licensing

By contributing, you agree that your contributions will be licensed under the Apache 2.0 License.

---

## Getting Help

- **Questions**: Open a GitHub discussion
- **Issues**: Use the issue tracker
- **Chat**: Join our Discord (link in README)
- **Email**: contact@example.com

---

## Recognition

All contributions are recognized in:
- [CONTRIBUTORS.md](CONTRIBUTORS.md) - Full list
- Pull Request history - Git history
- Release notes - Major contributions

Thank you for contributing! 🎉
