"""Local MLX QLoRA on the planner's numeric note features."""
import sys
from pathlib import Path

import mlx.core as mx
import mlx.nn as nn
import mlx.optimizers as optim
import numpy as np
from mlx.utils import tree_flatten
from mlx_lm.tuner.lora import LoRALinear
from mlx_lm.utils import load_model

data_root = Path('build/qrun')
long_run = '--long' in sys.argv
work = data_root/'two_epochs' if long_run else data_root
mx.random.seed(42)
rng = np.random.default_rng(42)


class Planner(nn.Module):
    def __init__(self):
        super().__init__()
        base, config = load_model(Path('build/qbase'))
        assert config['quantization']['bits'] == 4
        self.body = base.model
        self.input = nn.Linear(26, 1024, bias=False)
        self.freeze()
        for layer in self.body.layers[-4:]:
            attn = layer.self_attn
            for name in ('q_proj', 'v_proj'):
                setattr(attn, name, LoRALinear.from_base(getattr(attn, name), r=8, scale=2))
        self.head = nn.Linear(1024, 140)
        self.head.bias = mx.full((140,), -4.)

    def __call__(self, x):
        h = (self.input(x) * .04).astype(mx.float16)
        return self.head(self.body(None, input_embeddings=h).astype(mx.float32))


def loss(model, x, y):
    logits = model(x)
    costs = mx.logaddexp(logits, 0.) - logits * y
    valid = mx.sum(mx.abs(x), axis=-1) > 0
    per_note = costs[:, :, :14].mean(-1) + 6 * x[:, :, 10] * costs[:, :, 14:].mean(-1)
    return (per_note * valid).sum() / valid.sum()


model = Planner()
work.mkdir(exist_ok=True)
checkpoint = work/'adapter.safetensors'
if '--reload' in sys.argv:
    saved = mx.load(str(checkpoint))
    model.input.weight = saved.pop('projection')
    assert saved.keys() == dict(tree_flatten(model.trainable_parameters())).keys()
    model.load_weights(list(saved.items()), strict=False)
else:
    params = dict(tree_flatten(model.trainable_parameters()))
    print(list(params))
    assert sum('lora_b' in k for k in params) == 8 and len(params) == 18
    optimizer = optim.AdamW(learning_rate=.0005)
    step = nn.value_and_grad(model, loss)
    with np.load(data_root/'train.npz') as data:
        x, y = data['x'], data['y']
    order = rng.permutation(len(x))
    epochs = [order, rng.permutation(len(x))] if long_run else [order[:1600]]
    batches = (a[j:j+4] for a in epochs for j in range(0, len(a), 4))
    for i, ids in enumerate(batches, 1):
        value, grads = step(model, mx.array(x[ids]), mx.array(y[ids], mx.float32))
        optimizer.update(model, grads)
        mx.eval(model.parameters(), optimizer.state, value)
        if i % 100 == 0 or i == sum((len(a)+3)//4 for a in epochs):
            print(i, value.item())
        if long_run and i == 400:
            original = mx.load(str(data_root/'adapter.safetensors'))
            current = dict(tree_flatten(model.trainable_parameters()), projection=model.input.weight)
            print('Step 400 maximum difference', max(mx.max(mx.abs(v-original[k])).item()
                                                    for k, v in current.items()))
    weights = dict(tree_flatten(model.trainable_parameters()))
    for k, v in weights.items():
        if 'lora_b' in k:
            assert 0 < mx.linalg.norm(v).item() < float('inf')
    mx.save_safetensors(str(checkpoint), dict(weights, projection=model.input.weight))
model.eval()
with np.load(data_root/'test.npz') as data:
    for k, key in enumerate(data.files):
        a = data[key]
        scores = np.concatenate([np.array(mx.sigmoid(model(mx.array(a[j:j+8]))))
                                 for j in range(0, len(a), 8)])
        assert np.isfinite(scores).all()
        np.save(work/f'{k}.npy', scores.reshape(-1, 10, 14))
print('Peak MLX bytes', mx.get_peak_memory())
