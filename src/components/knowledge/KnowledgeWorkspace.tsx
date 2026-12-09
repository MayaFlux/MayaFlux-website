import { useEffect, useMemo, useRef, useState } from 'react';
import { Background, Controls, MiniMap, Position, ReactFlow, useNodesState, type Edge, type Node } from '@xyflow/react';
import {
  indexKnowledgeGraph, type EvidenceKind, type KnowledgeEdge, type KnowledgeIndex,
  type KnowledgeNeighbor, type KnowledgeNode,
} from '../../data/knowledge';

const kinds = {
  page: 'Article', passage: 'Passage', symbol: 'API reference',
  source: 'Repository source', workflow: 'Workflow',
};
const relationships = {
  contains: 'Article passage', reference: 'API reference', source: 'Repository link',
  workflow: 'Workflow mention', link: 'Article link',
};
const evidenceLabels: Record<EvidenceKind, string> = {
  code: 'Code example',
  prose: 'Prose mention',
  heading: 'Heading',
  'authored-link': 'Authored link',
};
const initialFocus = 'workflow:time-maps';
const graphLimit = 12;
const resultLimit = 24;
const nodeWidth = 172;
const nodeHeight = 64;
const nodeDimensions: Pick<Node, 'width' | 'height' | 'handles'> = {
  width: nodeWidth,
  height: nodeHeight,
  handles: [
    { type: 'target', position: Position.Top, x: nodeWidth / 2, y: 0, width: 0, height: 0 },
    { type: 'source', position: Position.Bottom, x: nodeWidth / 2, y: nodeHeight, width: 0, height: 0 },
  ],
};

const fragment = (id: string) => '#node=' + encodeURIComponent(id);
const requestedFocus = () => new URLSearchParams(location.hash.slice(1)).get('node') ?? initialFocus;
const edgeId = ({ source, target, kind }: KnowledgeEdge) => JSON.stringify([source, target, kind]);

function shortText(text: string, length: number) {
  return text.length > length ? text.slice(0, length).trimEnd() + '…' : text;
}

function graphLabel(node: KnowledgeNode) {
  if (node.kind === 'passage') return shortText((node.text ?? node.label).replace(/\s+/g, ' '), 64);
  return shortText(node.label, 64);
}

function NearbyGraph({ focus, related, selected, onFocus, onInspect }: {
  focus: KnowledgeNode;
  related: KnowledgeNeighbor[];
  selected?: string;
  onFocus: (id: string) => void;
  onInspect: (id: string) => void;
}) {
  const visible = [...new Map(related.map(({ node }) => [node.id, node])).values()].slice(0, graphLimit);
  const visibleIds = new Set(visible.map(({ id }) => id));
  const graphNodes: Node[] = [{
    ...nodeDimensions,
    id: focus.id,
    data: { label: graphLabel(focus) },
    position: { x: 0, y: 0 },
    className: 'workspace-focus-node',
  }, ...visible.map((node, index) => {
    const angle = index * 2 * Math.PI / visible.length - Math.PI / 2;
    return {
      ...nodeDimensions,
      id: node.id,
      data: { label: graphLabel(node) },
      position: { x: 450 * Math.cos(angle), y: 265 * Math.sin(angle) },
      className: 'workspace-node-' + node.kind,
    };
  })];
  const edges: Edge[] = related.filter(({ node }) => visibleIds.has(node.id)).map(({ edge, node }) => {
    const id = edgeId(edge);
    return {
      id,
      source: edge.source,
      target: edge.target,
      selected: selected === id,
      ariaLabel: `Show evidence for ${relationships[edge.kind].toLowerCase()} connecting ${graphLabel(focus)} and ${graphLabel(node)}`,
      domAttributes: {
        onKeyDown: (event) => {
          if (event.key !== 'Enter' && event.key !== ' ') return;
          event.preventDefault();
          onInspect(id);
        },
      },
    };
  });
  const [nodes, , onNodesChange] = useNodesState(graphNodes);

  return (
    <div className="workspace-graph" aria-label="Selected node and nearby connections">
      <ReactFlow
        nodes={nodes}
        edges={edges}
        onNodesChange={onNodesChange}
        onNodeClick={(_, node) => onFocus(node.id)}
        onEdgeClick={(_, edge) => onInspect(edge.id)}
        nodesConnectable={false}
        deleteKeyCode={null}
        fitView
        minZoom={0.25}
        maxZoom={2}
      >
        <Background />
        <Controls showInteractive={false} />
        <MiniMap position="bottom-right" pannable zoomable />
      </ReactFlow>
    </div>
  );
}

function Connections({ focus, related, nodes }: {
  focus: KnowledgeNode;
  related: KnowledgeNeighbor[];
  nodes: Map<string, KnowledgeNode>;
}) {
  const [selected, setSelected] = useState<string>();
  const evidenceHeading = useRef<HTMLHeadingElement>(null);
  const connection = selected ? related.find(({ edge }) => edgeId(edge) === selected) : undefined;
  const passage = connection && nodes.get(connection.edge.kind === 'contains' ? connection.edge.target : connection.edge.source);
  const article = passage?.page ? nodes.get(passage.page) : undefined;

  function inspect(id: string) {
    setSelected(id);
    evidenceHeading.current?.focus();
  }

  return (
    <>
      <NearbyGraph focus={focus} related={related} selected={selected}
        onFocus={(target) => { location.hash = fragment(target); }} onInspect={inspect} />
      <section id="workspace-evidence" className="workspace-evidence" aria-labelledby="workspace-evidence-title">
        <h3 id="workspace-evidence-title" ref={evidenceHeading} tabIndex={-1}>Connection evidence</h3>
        {connection && passage ? (
          <>
            <p className="workspace-meta">{relationships[connection.edge.kind]} · {connection.edge.evidence.map((kind) => evidenceLabels[kind]).join(' · ')}</p>
            <p>{[article?.label, passage.label !== article?.label ? passage.label : undefined].filter(Boolean).join(' › ')}</p>
            {passage.format === 'code' ? <pre><code>{passage.text}</code></pre> : <blockquote>{passage.text}</blockquote>}
            <ul className="workspace-evidence-links">
              {passage.href && <li><a href={passage.href}>Read source passage</a></li>}
              {passage.format === 'code' && <li><a href={'/knowledge/' + fragment(passage.id)}>Open highlighted code preview</a></li>}
            </ul>
          </>
        ) : <p>{related.length ? 'Select a graph line or use a connection’s Evidence button.' : 'This item has no indexed connections.'}</p>}
      </section>
      {related.length > 0 && <>
        <h3>Connections</h3>
        <ul className="workspace-list">
          {related.map(({ node, edge }) => {
            const id = edgeId(edge);
            return (
              <li key={id} className="workspace-connection">
                <div>
                  <a href={fragment(node.id)}>{node.label}</a>
                  <small>{relationships[edge.kind]}</small>
                  {node.text && <p>{shortText(node.text.replace(/\s+/g, ' '), 220)}</p>}
                </div>
                <button type="button" aria-controls="workspace-evidence" aria-pressed={selected === id}
                  aria-label={`Evidence for ${relationships[edge.kind].toLowerCase()} connecting to ${graphLabel(node)}`}
                  onClick={() => inspect(id)}>Evidence</button>
              </li>
            );
          })}
        </ul>
      </>}
    </>
  );
}

export default function KnowledgeWorkspace() {
  const [index, setIndex] = useState<KnowledgeIndex>();
  const [loadError, setLoadError] = useState(false);
  const [id, setId] = useState(initialFocus);
  const [query, setQuery] = useState('');

  useEffect(() => {
    setId(requestedFocus());
    const updateFocus = () => setId(requestedFocus());
    window.addEventListener('hashchange', updateFocus);
    const controller = new AbortController();
    fetch('/knowledge/index.json', { signal: controller.signal })
      .then(async (response) => {
        if (!response.ok) throw new Error('Index unavailable');
        setIndex(await response.json() as KnowledgeIndex);
      })
      .catch(() => {
        if (!controller.signal.aborted) setLoadError(true);
      });
    return () => {
      controller.abort();
      window.removeEventListener('hashchange', updateFocus);
    };
  }, []);

  const graph = useMemo(() => index && indexKnowledgeGraph(index), [index]);
  const searchable = useMemo(() => index ? index.nodes.map((node) => ({
    node,
    name: node.label.toLowerCase(),
    text: [node.text, node.description, node.lesson?.series, node.lesson?.title].filter(Boolean).join(' ').toLowerCase(),
  })) : [], [index]);
  const terms = query.toLowerCase().match(/[\p{L}\p{N}_:]+/gu) ?? [];
  const matches = terms.length ? searchable.flatMap(({ node, name, text }) => {
    const scores = terms.map((term) => Number(name.includes(term)) * (node.kind === 'passage' ? 2 : 8) + Number(text.includes(term)) * 4);
    return scores.every(Boolean) ? [{ node, score: scores.reduce((sum, score) => sum + score, 0) }] : [];
  }).sort((left, right) => right.score - left.score).map(({ node }) => node) :
    (index?.nodes ?? []).filter(({ kind }) => kind === 'workflow');
  const focus = graph?.nodes.get(id) ?? graph?.nodes.get(initialFocus);

  return (
    <section data-knowledge-workspace>
      <div className="workspace-search">
        <label htmlFor="workspace-query">Find an article, workflow, or API</label>
        <input id="workspace-query" type="search" value={query} disabled={!graph}
          onChange={(event) => setQuery(event.currentTarget.value)} />
      </div>
      {!graph ? <p role="status">{loadError ? 'The knowledge index could not be loaded.' : 'Loading the knowledge index…'}</p> : (
        <div className="workspace-columns">
          <section aria-label={terms.length ? 'Search results' : 'Workflows'}>
            <h2>{terms.length ? 'Search results' : 'Workflows'}</h2>
            {terms.length > 0 && <p className="workspace-meta" role="status">{matches.length} results</p>}
            <ul className="workspace-list">
              {matches.slice(0, resultLimit).map((node) => (
                <li key={node.id}>
                  <a href={fragment(node.id)} aria-current={node.id === focus?.id ? 'true' : undefined}>{node.label}</a>
                  <small>{kinds[node.kind]}</small>
                  {node.text && <p>{shortText(node.text, 140)}</p>}
                </li>
              ))}
            </ul>
          </section>
          {focus && (
            <section aria-labelledby="workspace-selection">
              <p className="workspace-meta">{kinds[focus.kind]}</p>
              <h2 id="workspace-selection">{focus.label}</h2>
              {focus.lesson && <p className="workspace-meta">{focus.lesson.series} · Lesson {focus.lesson.position} of {focus.lesson.total}</p>}
              {focus.compatibility === 'nightly' && <p className="workspace-meta">Requires MayaFlux nightly</p>}
              {(focus.text || focus.description) && <p>{focus.text ?? focus.description}</p>}
              {focus.href && <a href={focus.href}>{focus.kind === 'passage' ? 'Read this passage' : 'Open source'}</a>}
              {focus.format === 'code' && <p><a href={'/knowledge/' + fragment(focus.id)}>Open highlighted code preview</a></p>}
              <Connections key={focus.id} focus={focus} related={graph.neighbors.get(focus.id) ?? []} nodes={graph.nodes} />
            </section>
          )}
        </div>
      )}
    </section>
  );
}
